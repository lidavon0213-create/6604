/************************************************************************************************/
/**
 * 文件：uart_bsp.c
 * 说明：UART 板级支持函数，实现单线半双工模式配置及收发测试。
 */
/************************************************************************************************/

/*------------------------------------------头文件引用------------------------------------------*/
#include "uart_bsp.h"

/*-------------------------------------------宏定义---------------------------------------------*/
#define BUF_LEN 8

/*--------------------------------------------全局变量------------------------------------------*/
uint8_t g_tx_buffer[BUF_LEN] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88};
uint8_t g_rx_buffer[BUF_LEN] = {0};

/*-------------------------------------------函数定义-------------------------------------------*/

/**
 * 功能：配置指定 UART 为单线半双工模式并使能外设
 * 参数：uartx 目标 UART 外设指针（UART1 或 UART2）
 * 返回值：无
 */
void bsp_uart_set_half_duplex(UART_t *uartx)
{
	/* 使能单线半双工 */
	std_uart_half_duplex_enable(uartx);
	std_uart_enable(uartx);
}

/**
 * 功能：在单线半双工模式下执行两个 UART 之间的收发测试
 * 参数：tx_uartx 发送端 UART 外设指针；rx_uartx 接收端 UART 外设指针
 * 返回值：无
 */
void bsp_uart_tx_rx(UART_t *tx_uartx, UART_t *rx_uartx)
{
	int i = 0;

	for (i = 0; i < BUF_LEN; i++)
	{
		/* 查询发送缓冲区空标志 */
		while (!std_uart_get_flag(tx_uartx, UART_FLAG_TXE))
		{
		}

		std_uart_tx_write_data(tx_uartx, g_tx_buffer[i]);

		/* 查询接收缓冲区非空标志 */
		while (!std_uart_get_flag(rx_uartx, UART_FLAG_RXNE))
		{
		}

		g_rx_buffer[i] = std_uart_rx_read_data(rx_uartx);
	}
}
