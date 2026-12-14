/************************************************************************************************/
/**
 * @file               common.h
 * @author             MCU Ecosystem Development Team
 * @brief              COMMON头文件。
 *
 **************************************************************************************************
 * @attention
 * Copyright (c) CEC Huada Electronic Design Co.,Ltd. All rights reserved.
 *
 **************************************************************************************************
 */

#ifndef COMMON_H
#define COMMON_H

#ifdef __cplusplus
extern "C"
{
#endif

#include "ciu32f003_std.h"
#include "ciu32f003_std_tim.h"

/* 系统时基：TIM1 中断周期（单位：微秒） */
#define TIMEBASE_US 50u

    void system_clock_config(void);
    void systick_timebase_init(void);
    unsigned long int get_system_time_us(void);
    void timebase_timer_init(void);
    void gpio_init(void);
    void uart_init(void);

#ifdef __cplusplus
}
#endif

#endif /* COMMON_H */
