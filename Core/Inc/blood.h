/*
 * blood.h
 *
 *  Created on: Mar 4, 2025
 *      Author: 86198
 */

/**
 * ************************************************************************
 *
 * @file blood.h
 * @author zxr
 * @brief
 *
 * ************************************************************************
 * @copyright Copyright (c) 2024 zxr
 * ************************************************************************
 */
#ifndef _BLOOD_H
#define _BLOOD_H


#define RAW_DATA_LENGTH 512
#define ANALYZE_START 50
#define ANALYZE_END 450
#define ANALYZE_LENGTH (ANALYZE_END - ANALYZE_START + 1)
#define MOVING_AVERAGE_WINDOW 8

#include "main.h"
#include "MAX30102.h"
#include "algorithm.h"
#include "math.h"



void blood_data_translate(void);
void blood_data_update(void);
void blood_Loop(void);
void calculate_differentials(void);
void extract_features(void);
float calculate_ptt();
#endif




