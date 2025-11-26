/*
 * algorithm.h
 *
 *  Created on: Mar 4, 2025
 *      Author: 86198
 */

/**
 * ************************************************************************
 *
 * @file algorithm.h
 * @author zxr
 * @brief
 *
 * ************************************************************************
 * @copyright Copyright (c) 2024 zxr
 * ************************************************************************
 */
#ifndef __ALGORITHM_H
#define __ALGORITHM_H

#define FFT_N 			512     //定义傅里叶变换的点数
#define START_INDEX 	8  		//低频过滤阈值

struct compx     	//定义一个复数结构
{
	float real;
	float imag;
};

typedef struct		//定义一个直流滤波器结构体
{
	float w;
	int init;
	float a;
}DC_FilterData;		//用于存储直流滤波器的参数


typedef struct		//定义一个带宽滤波器结构体
{
	float v0;
	float v1;
}BW_FilterData;		//用于存储带宽滤波器的参数



double my_floor(double x);

double my_fmod(double x, double y);

double XSin( double x );

double XCos( double x );

int qsqrt(int a);


struct compx EE(struct compx a,struct compx b);

void FFT(struct compx *xin);

int find_max_num_index(struct compx *data,int count);
float dc_filter(float input,DC_FilterData * df);
int bw_filter(int input,BW_FilterData * bw);


#endif



