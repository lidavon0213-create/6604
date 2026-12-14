/************************************************************************************************/
/**
 * @file               main.h
 * @author             MCU Ecosystem Development Team
 * @brief              主程序接口声明。
 *
 *
 **************************************************************************************************
 * @attention
 * Copyright (c) CEC Huada Electronic Design Co.,Ltd. All rights reserved.
 *
 **************************************************************************************************
 */

/* 避免头文件重复包含。 */
#ifndef MAIN_H
#define MAIN_H

#ifdef __cplusplus
extern "C"
{
#endif

/*------------------------------------------includes--------------------------------------------*/
#include "common.h"
#include "uart_bsp.h"

#ifdef __cplusplus
}
#endif

#define USER_BUTTON_EXTI_PORT EXTI_GPIOA
#define USER_BUTTON_EXTI_LINE EXTI_LINE_GPIO_PIN5

void EXTI4_7_IRQHandler(void);
void EXTI2_3_IRQHandler(void);

void Rf_Data_Buff_Init(uint8_t *data_buff);

#endif /* MAIN_H */
