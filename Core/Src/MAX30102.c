/**
 * ************************************************************************
 *
 * @file MAX30102.c
 * @author zxr
 * @brief
 *
 * ************************************************************************
 * @copyright Copyright (c) 2024 zxr
 * ************************************************************************
 */
#include "MAX30102.h"
#include "gpio.h"
#include "oled.h"
#include "font.h"
#include "string.h"
#include "usart.h"
#include "dma.h"
#include "stdio.h"
extern DMA_HandleTypeDef hdma_usart2_rx;
extern DMA_HandleTypeDef hdma_usart2_tx;
uint32_t fifo_red;  //定义FIFO中的红光数据
uint32_t fifo_ir;   //定义FIFO中的红外光数据
_Bool finger=0;

/**
 * ************************************************************************
 * @brief 向MAX30102寄存器写入一个值
 *
 * @param[in] addr  寄存器地址
 * @param[in] data  传输数据
 *
 * @return
 * ************************************************************************
 */
uint8_t max30102_write_reg(uint8_t addr, uint8_t data)
{
  HAL_I2C_Mem_Write(&hi2c1, MAX30102_Device_address,	addr,	1,	&data,1,HAL_MAX_DELAY);
  return 1;
}


/**
 * ************************************************************************
 * @brief 读取MAX30102寄存器的一个值
 *
 * @param[in] addr  寄存器地址
 *
 * @return
 * ************************************************************************
 */
uint8_t max30102_read_reg(uint8_t addr )
{
  uint8_t data=0;
  HAL_I2C_Mem_Read(&hi2c1, MAX30102_Device_address, addr, 1, &data, 1, HAL_MAX_DELAY);
  return data;
}


/**
 * ************************************************************************
 * @brief MAX30102传感器复位
 *
 *
 * @return
 * ************************************************************************
 */
uint8_t Max30102_reset(void)
{
	if(max30102_write_reg(REG_MODE_CONFIG, 0x40))//向模式配置寄存器发送1000000，将reset置为1
        return 1;
    else
        return 0;
}

/**
 * ************************************************************************
 * @brief MAX30102传感器模式配置
 *
 *
 * ************************************************************************
 */
void MAX30102_Config(void)
{
	max30102_write_reg(REG_INTR_ENABLE_1,0xc0);
	max30102_write_reg(REG_INTR_ENABLE_2,0x00);
	max30102_write_reg(REG_FIFO_WR_PTR,0x00);//FIFO_WR_PTR[4:0]
	max30102_write_reg(REG_OVF_COUNTER,0x00);//OVF_COUNTER[4:0]
	max30102_write_reg(REG_FIFO_RD_PTR,0x00);//FIFO_RD_PTR[4:0]

	max30102_write_reg(REG_FIFO_CONFIG,0x0f);//sample avg = 1, fifo rollover=false, fifo almost full = 17
	max30102_write_reg(REG_MODE_CONFIG,0x03);//0x02 for Red only, 0x03 for SpO2 mode 0x07 multimode LED
	max30102_write_reg(REG_SPO2_CONFIG,0x27);	// SPO2_ADC range = 4096nA, SPO2 sample rate (50 Hz), LED pulseWidth (400uS)
	max30102_write_reg(REG_LED1_PA,0x32);//Choose value for ~ 10mA for LED1
	max30102_write_reg(REG_LED2_PA,0x32);// Choose value for ~ 10mA for LED2
	max30102_write_reg(REG_PILOT_PA,0x7f);// Choose value for ~ 25mA for Pilot LED
}

/**
 * ************************************************************************
 * @brief 读取FIFO寄存器的数据
 *
 *
 * ************************************************************************
 */
/**
 * ************************************************************************
 * @brief 读取FIFO寄存器的数据（修正版）
 *
 * - 使用 uint32_t 存储 18 位数据，避免溢出
 * - 优化数据拼接逻辑，正确提取 18 位有效值
 * - 删除冗余代码
 * ************************************************************************
 */
/**
 * ************************************************************************
 * @brief 读取FIFO寄存器的数据（修正版）
 *
 * - 使用 uint32_t 存储 18 位数据，避免溢出
 * - 优化数据拼接逻辑，正确提取 18 位有效值
 * - 删除冗余代码
 * ************************************************************************
 */
void max30102_read_fifo(void)
{
    uint8_t ach_i2c_data[6]; // 存储从 FIFO 读取的 6 字节数据（红光 + 红外光各 3 字节）
    uint32_t red_raw, ir_raw;

    // 清除中断状态寄存器（通过读取操作自动清除标志位）
    max30102_read_reg(REG_INTR_STATUS_1);
    max30102_read_reg(REG_INTR_STATUS_2);

    // 从 REG_FIFO_DATA 连续读取 6 字节数据
    HAL_I2C_Mem_Read(
        &hi2c1,
        MAX30102_Device_address,
        REG_FIFO_DATA,
        I2C_MEMADD_SIZE_8BIT,
        ach_i2c_data,
        6,
        HAL_MAX_DELAY
    );

    // 解析红光数据（前 3 字节）
    red_raw = ((uint32_t)ach_i2c_data[0] << 16) |
             ((uint32_t)ach_i2c_data[1] << 8)  |
              (uint32_t)ach_i2c_data[2];
    fifo_red = red_raw >> 6; // 右移 6 位，保留高 18 位

    // 解析红外光数据（后 3 字节）
    ir_raw = ((uint32_t)ach_i2c_data[3] << 16) |
            ((uint32_t)ach_i2c_data[4] << 8)  |
             (uint32_t)ach_i2c_data[5];
    fifo_ir = ir_raw >> 6; // 右移 6 位，保留高 18 位

    // 过滤低信号（如未检测到手指时的噪声）
    if(fifo_ir<=10000&&finger==0)
    	{
    		fifo_ir=0;
    		finger=1;
    		HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, 0);
    		char tishi[50]="";
    		sprintf(tishi,"请放置手指");
    		OLED_NewFrame();
    		OLED_PrintString(0, 0, tishi, &font22x22, 0);
    		OLED_ShowFrame();
    	}
    else if(fifo_ir>=10000&&finger==1)
    {
		HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, 1);
		char tishi2[50]="";
		sprintf(tishi2,"重新检测中");
		OLED_NewFrame();
		OLED_PrintString(0, 0, tishi2, &font19x19, 0);
		OLED_ShowFrame();
		finger=0;
    }
    else if(fifo_ir>=10000&&finger==0)
    {
    	HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, 1);
    }
    	if(fifo_red<=10000)
    	{
    		fifo_red=0;
    	}
    	else if(fifo_red>=10000)
    	{
    	}

}
