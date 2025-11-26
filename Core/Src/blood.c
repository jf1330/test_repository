
/*
 * blood.c
 *
 *  Created on: Mar 4, 2025
 *      Author: 86198
 */

/**
 * ************************************************************************
 *
 * @file blood.c
 * @author zxr
 * @brief
 *
 * ************************************************************************
 * @copyright Copyright (c) 2024 zxr
 * ************************************************************************
 */
#include "blood.h"
#include "usart.h"
#include "dma.h"
#include "string.h"
#include "stdio.h"
#include "gpio.h"
#include "font.h"
#include "oled.h"
#include "stdlib.h"
int heart;		//定义心率
float SpO2;		//定义血氧饱和度
float SBP;      //定义高压
float DBP;      //定义低压
//调用外部变量
extern DMA_HandleTypeDef hdma_usart2_rx;
extern DMA_HandleTypeDef hdma_usart2_tx;
extern uint32_t fifo_red;		//定义FIFO中的红光数据
extern uint32_t fifo_ir;		//定义FIFO中的红外光数据

uint16_t g_fft_index = 0;         	 	//fft输入输出下标
struct compx s1[FFT_N+16];           	//FFT输入和输出：从S[1]开始存放，根据大小自己定义
struct compx s2[FFT_N+16];           	//FFT输入和输出：从S[1]开始存放，根据大小自己定义

float ppg_dc_removed[ANALYZE_LENGTH];// 去直流后的交流分量
float ppg_smoothed[ANALYZE_LENGTH];  // 移动平均后的平滑信号

float first_diff[ANALYZE_LENGTH - 1];  // 一阶差分（加速度脉搏波）
float second_diff[ANALYZE_LENGTH - 2]; // 二阶差分（加速脉搏波）

typedef struct {
    int index;     // 数据坐标（位置）
    float value;   // 信号值
} FeaturePoint;

FeaturePoint A_prime, C_prime;

#define CORRECTED_VALUE			47   			//标定血液氧气含量

/**
 * ************************************************************************
 * @brief 更新血氧数据
 * @note 从 MAX30102 的 FIFO 中读取红光和红外数据，并将它们存储到两个复数数组s1和s2中,
 * 		 这些数据随后可以用于进行傅里叶变换等后续处理
 *
 * ************************************************************************
 */
void blood_data_update(void)
{
	//标志位被使能时 读取FIFO
	g_fft_index=0;
	while(g_fft_index < FFT_N)
	{
		while(max30102_read_reg(REG_INTR_STATUS_1)&0x40 )
		{
			//读取FIFO
			max30102_read_fifo();  //read from MAX30102 FIFO2

			//将数据写入fft输入并清除输出
			if(g_fft_index < FFT_N)
			{
				//将数据写入fft输入并清除输出
				s1[g_fft_index].real = fifo_red;
				s1[g_fft_index].imag= 0;
				s2[g_fft_index].real = fifo_ir;
				s2[g_fft_index].imag= 0;
				g_fft_index++;
			}
		}
	}
}
/**
 * ************************************************************************
 * @brief 数据计算
 * @note 从 MAX30102 的 FIFO 中读取红光和红外数据，并将它们存储到两个复数数组s1和s2中,
 * 		 这些数据随后可以用于进行傅里叶变换等后续处理
 *
 * ************************************************************************
 */

void blood_data_translate(void)
{
	float n_denom;
	uint16_t i;

	//直流滤波
	float dc_red =0;
	float dc_ir =0;
	float ac_red =0;
	float ac_ir =0;

	for (i=0 ; i<FFT_N ; i++ )
	{
		dc_red += s1[i].real ;
		dc_ir +=  s2[i].real ;
	}
		dc_red =dc_red/FFT_N ;
		dc_ir =dc_ir/FFT_N ;

		for (i=0 ; i<FFT_N ; i++ )
	{
		s1[i].real =  s1[i].real - dc_red ;
		s2[i].real =  s2[i].real - dc_ir ;
	}
/*
		// 初始化结构体（假设 a = 0.95）
		DC_FilterData df = {
		    .w = 0.0f,     // 初始状态
		    .a = 0.85f,    // 滤波系数（需根据需求调整）
		    .init = 0       // 未使用，可忽略
		};


	for (i=0; i<FFT_N;i++)
	{
		//int dc_filter(int input,DC_FilterData * df)
		s1[i].real=dc_filter(s1[i].real,&df);
	}
*/
	//移动平均滤波
	for(i = 1;i < FFT_N-1;i++)
	{
		n_denom= ( s1[i-1].real + 2*s1[i].real + s1[i+1].real);
		s1[i].real=  n_denom/4.00;

		n_denom= ( s2[i-1].real + 2*s2[i].real + s2[i+1].real);
		s2[i].real=  n_denom/4.00;
	}

	//八点平均滤波
	for(i = 0;i < FFT_N-8;i++)
	{
		n_denom= ( s1[i].real+s1[i+1].real+ s1[i+2].real+ s1[i+3].real+ s1[i+4].real+ s1[i+5].real+ s1[i+6].real+ s1[i+7].real);
		s1[i].real=  n_denom/8.00;

		n_denom= ( s2[i].real+s2[i+1].real+ s2[i+2].real+ s2[i+3].real+ s2[i+4].real+ s2[i+5].real+ s2[i+6].real+ s2[i+7].real);
		s2[i].real=  n_denom/8.00;

	}

	for (int i = 0; i < ANALYZE_LENGTH; i++) {
			ppg_smoothed[i] = s1[ANALYZE_START + i].real;
		    }

	//开始变换显示
	g_fft_index = 0;
	//快速傅里叶变换
	FFT(s1);
	FFT(s2);

	for(i = 0;i < FFT_N;i++)
	{
		s1[i].real=sqrtf(s1[i].real*s1[i].real+s1[i].imag*s1[i].imag);
		s2[i].real=sqrtf(s2[i].real*s2[i].real+s2[i].imag*s2[i].imag);
	}
	//计算交流分量
	/*
	for (i=1 ; i<FFT_N ; i++ )
	{
		ac_red += s1[i].real ;
		ac_ir +=  s2[i].real ;
	}
*/

	//float ac_red = 0.0f, ac_ir = 0.0f;
	for (int i = 1; i < FFT_N; i++) {
	    ac_red += s1[i].real * s1[i].real;  // 幅值平方累加
	    ac_ir += s2[i].real * s2[i].real;
	}
	ac_red = sqrt(ac_red / FFT_N);          // 归一化并开方
	ac_ir = sqrt(ac_ir / FFT_N);

	int low_freq_check_index;//低频段能量检查终止位置
	for(low_freq_check_index = 0;i < 50;i++)//低频段能量检查终止位置
	{
		if(s1[low_freq_check_index].real<=10)
			break;
	}

	//读取峰值点的横坐标  结果的物理意义为
	int s1_max_index = find_max_num_index(s1, 60);
	int s2_max_index = find_max_num_index(s2, 60);
		//心率计算
		uint16_t Heart_Rate = 60.00 * SAMPLES_PER_SECOND * s1_max_index / FFT_N;
		heart = Heart_Rate;
		//血氧系数R的计算
		float R = (ac_red * dc_ir) / (ac_ir * dc_red);
		// 血氧计算
		float sp02_num = -25.0 * R * R + 15.0 * R + 98.0;
		// 限制血氧值在合理范围（0%~100%）
		if (sp02_num > 100.0) SpO2 = 100.0;
		else if (sp02_num < 0.0) SpO2 = 0.0;
		else SpO2 = sp02_num;
		//状态正常






	//结束变换显示
}



/**
 * 差分处理
 *
 */

void calculate_differentials(void) {
    // 第一次微分（一阶差分）
    for (int i = 0; i < ANALYZE_LENGTH - 1; i++) {
        first_diff[i] = ppg_smoothed[i + 1] - ppg_smoothed[i];
    }

    // 第二次微分（二阶差分）
    for (int i = 0; i < ANALYZE_LENGTH - 2; i++) {
        second_diff[i] = first_diff[i + 1] - first_diff[i];
    }
}


void extract_features() {
    // 寻找二阶差分信号中的前5个极大值点
    FeaturePoint top5[5] = {0};
    for (int i = 0; i < ANALYZE_LENGTH - 2; i++) {
        // 检查极大值条件：二阶差分大于左右邻点
        if (second_diff[i] > second_diff[i-1] && second_diff[i] > second_diff[i+1]) {
            // 更新前5大值
            for (int j = 0; j < 5; j++) {
                if (second_diff[i] > top5[j].value) {
                    for (int k = 4; k > j; k--) {
                        top5[k] = top5[k-1];
                    }
                    top5[j].index = i;
                    top5[j].value = second_diff[i];
                    break;
                }
            }
        }
    }

    // 过滤假极大值（坐标差小于2）
    int valid_count = 5;
    for (int i = 0; i < valid_count; i++) {
        for (int j = i + 1; j < valid_count; j++) {
            if (abs(top5[i].index - top5[j].index) < 2) {
                // 删除较小值点
                if (top5[i].value < top5[j].value) {
                    for (int k = i; k < valid_count - 1; k++) {
                        top5[k] = top5[k+1];
                    }
                } else {
                    for (int k = j; k < valid_count - 1; k++) {
                        top5[k] = top5[k+1];
                    }
                }
                valid_count--;
            }
        }
    }

    // 取剩余的第一个极大值作为A'
    A_prime = top5[0];

    // 从A'向前找第一个极小值B'
    int B_index = A_prime.index;
    while (B_index > 0 && second_diff[B_index] <= second_diff[B_index - 1]) {
        B_index--;
    }

    // 从B'向前找第一个极大值C'
    int C_index = B_index;
    while (C_index > 0 && second_diff[C_index] >= second_diff[C_index - 1]) {
        C_index--;
    }

    // 更新C'
    C_prime.index = C_index;
    C_prime.value = second_diff[C_index];
}

/**
 * PTT计算
 *
 */
float calculate_ptt() {
    // 计算时间间隔（假设采样率为100Hz）
    float time_per_sample = 1.0 / SAMPLES_PER_SECOND;

    // 计算A'和C'之间的时间差
    int delta_index = A_prime.index - C_prime.index;
    float ptt = delta_index * time_per_sample;

    return ptt;
}


/**
 * ************************************************************************
 * @brief 心率血氧血压循环函数
 *
 *
 * ************************************************************************
 */

void blood_Loop(void)
{
	//血液信息获取
	blood_data_update();
	//血液信息转换
	blood_data_translate();
	calculate_differentials();
	extract_features();
	float ptt = calculate_ptt();
	 SBP = 144.0383 - 295.4653 * ptt;
	 DBP = 76.2473 - 89.9293 *ptt;
	SpO2 = (SpO2 > 99.99) ? 99.99:SpO2;
	char message1[20]="";
		char message2[20]="";
		char message[50]="";
		char message3[20]="";
		char message4[20]="";
		sprintf(message1,"%3d/min", heart);
		sprintf(message2,"%2d%%",(int)SpO2);
		sprintf(message3,"%d",(int)SBP);
		sprintf(message4,"%d",(int)DBP);
		sprintf(message,"心率:%3d/min\n血氧:%2d%%\n高压:%d\n低压:%d",heart,(int)SpO2,(int)SBP,(int)DBP);
		OLED_NewFrame();
		OLED_PrintString(0, 0, "心率:", &font15x15, 0);
		OLED_PrintString(0, 20,"血氧:", &font715x15,0);
		OLED_PrintString(0, 40,"高/低压" ,&fontgy15x15,0);
		//OLED_PrintString(0, 80,"高压" ,&fontgy15x15,0);
		OLED_PrintString(50,0 , message1, &font16x16, 0);
		OLED_PrintString(50,20, message2, &font16x16, 0);
		OLED_PrintString(60,40, message3, &font16x16, 0);
		OLED_PrintString(90,40, message4, &font16x16, 0);
		OLED_ShowFrame();

	HAL_UART_Transmit_DMA(&huart2,message, sizeof(message));
	   __HAL_DMA_DISABLE_IT(&hdma_usart2_rx,DMA_IT_HT);//关闭DMA的传输过半中断


}









