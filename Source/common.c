/************************************************************************************************/
/**
 * @file               common.c
 * @author             MCU Ecosystem Development Team
 * @brief              通用函数或本外设相关的配置实现函数。
 *
 **************************************************************************************************
 * @attention
 * Copyright (c) CEC Huada Electronic Design Co.,Ltd. All rights reserved.
 *
 **************************************************************************************************
 */

#include "common.h"
#include "YN2410_Control.h"

static volatile unsigned long int g_system_time_us = 0;

void system_clock_config(void)
{
    std_flash_set_latency(FLASH_LATENCY_1CLK);
    std_rcc_rch_enable();
    while (std_rcc_get_rch_ready() != RCC_CSR1_RCHRDY)
        ;
    std_rcc_set_sysclk_source(RCC_SYSCLK_SRC_RCH);
    while (std_rcc_get_sysclk_source() != RCC_SYSCLK_SRC_STATUS_RCH)
        ;
    std_rcc_set_ahbdiv(RCC_HCLK_DIV1);
    std_rcc_set_apbdiv(RCC_PCLK_DIV1);
    SystemCoreClock = RCH_VALUE;
}

unsigned long int get_system_time_us(void)
{
    return g_system_time_us;
}

void systick_timebase_init(void)
{
    timebase_timer_init();
}

void timebase_timer_init(void)
{
    std_tim_basic_init_t basic_init_struct = {0};
    unsigned long int tmp_psc_value = 0;

    g_system_time_us = 0;

    std_rcc_apb2_clk_enable(RCC_PERIPH_CLK_TIM1);

    /* 1MHz 计数，period = 50 → 50us 中断 */
    tmp_psc_value = (unsigned long int)((SystemCoreClock / 1000000U) - 1U);

    basic_init_struct.prescaler = tmp_psc_value;
    basic_init_struct.counter_mode = TIM_COUNTER_MODE_UP;
    basic_init_struct.period = TIMEBASE_US - 1U;
    basic_init_struct.clock_div = TIM_CLOCK_DTS_DIV1;
    basic_init_struct.repeat_counter = 0x00;
    std_tim_init(TIM1, &basic_init_struct);

    std_tim_clear_flag(TIM1, TIM_FLAG_UPDATE);
    std_tim_interrupt_enable(TIM1, TIM_INTERRUPT_UPDATE);
    NVIC_SetPriority(TIM1_BRK_UP_TRG_COM_IRQn, NVIC_PRIO_0);
    NVIC_EnableIRQ(TIM1_BRK_UP_TRG_COM_IRQn);
    std_tim_enable(TIM1);
}

void TIM1_BRK_UP_TRG_COM_IRQHandler(void)
{
    if (std_tim_get_interrupt_enable(TIM1, TIM_INTERRUPT_UPDATE))
    {
        std_tim_clear_flag(TIM1, TIM_FLAG_UPDATE);
        g_system_time_us += TIMEBASE_US;
    }
}

void gpio_init(void)
{
    std_gpio_init_t gpio_config = {0};
    std_rcc_gpio_clk_enable(RCC_PERIPH_CLK_GPIOA);

    gpio_config.pin = GPIO_PIN_3;
    gpio_config.mode = GPIO_MODE_ALTERNATE;
    gpio_config.pull = GPIO_PULLUP;
    gpio_config.output_type = GPIO_OUTPUT_OPENDRAIN;
    gpio_config.alternate = GPIO_AF1_UART1;
    std_gpio_init(GPIOA, &gpio_config);

    gpio_config.pin = GPIO_PIN_7;
    gpio_config.mode = GPIO_MODE_INPUT;
    gpio_config.pull = GPIO_PULLUP;
    gpio_config.output_type = GPIO_OUTPUT_PUSHPULL;
    std_gpio_init(GPIOA, &gpio_config);

    std_rcc_gpio_clk_enable(RCC_PERIPH_CLK_GPIOB);
    gpio_config.pin = GPIO_PIN_1;
    gpio_config.mode = GPIO_MODE_OUTPUT;
    gpio_config.pull = GPIO_PULLUP;
    gpio_config.output_type = GPIO_OUTPUT_PUSHPULL;
    std_gpio_init(GPIOB, &gpio_config);

    /* PC1：逻辑分析仪测试点，推挽输出，初始低电平 */
    std_rcc_gpio_clk_enable(RCC_PERIPH_CLK_GPIOC);
    gpio_config.pin = GPIO_PIN_1;
    gpio_config.mode = GPIO_MODE_OUTPUT;
    gpio_config.pull = GPIO_NOPULL;
    gpio_config.output_type = GPIO_OUTPUT_PUSHPULL;
    std_gpio_init(GPIOC, &gpio_config);
    std_gpio_reset_pin(GPIOC, GPIO_PIN_1);
}

void uart_init(void)
{
    std_uart_init_t uart_confg = {0};
    std_rcc_apb2_clk_enable(RCC_PERIPH_CLK_UART1);
    std_rcc_apb1_clk_enable(RCC_PERIPH_CLK_UART2);

    uart_confg.baudrate = 1000000;   /* 1Mbps */
    uart_confg.direction = UART_DIRECTION_SEND_RECEIVE;
    uart_confg.wordlength = UART_WORDLENGTH_8BITS;
    uart_confg.stopbits = UART_STOPBITS_1;
    uart_confg.parity = UART_PARITY_NONE;
    std_uart_init(UART1, &uart_confg);
    std_uart_init(UART2, &uart_confg);
}

