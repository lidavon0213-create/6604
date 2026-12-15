/*------------------------------------------头文件引用------------------------------------------*/
#include "main.h"
#include "stdio.h"
#include <string.h>
#include "YN2410.h"
#include "YN2410_Control.h"

#define Rx_mode 1 /* 1: ESB 接收模式（自动回发 ACK 载荷），0: ESB 发送模式（接收 ACK 载荷） */

/*------------------------------------------全局变量--------------------------------------------*/
u32 send_data_cnt = 0x00;
u8 irq_status = 0x00;
u8 Tx_cnt = 0x00;

/**
 * 功能：重定向标准输出字符到 UART1 发送寄存器
 * 参数：ch 待发送字符；f 文件流指针
 * 返回值：已发送的字符
 */
int fputc(int ch, FILE *f)
{
	while (!std_uart_get_flag(UART1, UART_FLAG_TXE))
	{
	}
	std_uart_tx_write_data(UART1, ch);
	return ch;
}

/**
 * 功能：EXTI4~7 外部中断服务函数，响应按键中断并置位标志
 * 参数：无
 * 返回值：无
 */
void EXTI4_7_IRQHandler(void)
{
	if (std_exti_get_pending_status(USER_BUTTON_EXTI_LINE))
	{
		std_exti_clear_pending(USER_BUTTON_EXTI_LINE);
		irq_status = 1;
	}
}

/**
 * 功能：程序主入口，完成系统与射频初始化并执行 ESB 收发主循环
 * 参数：无
 * 返回值：int（主循环永不返回）
 */
int main(void)
{
	u8 i = 0;

	system_clock_config();
	systick_timebase_init();
	std_delay_init();

	gpio_init();
	YN2410_GpioInit();
	uart_init();
	bsp_uart_set_half_duplex(UART1);

	std_delayms(450); /* 上电延时 450ms */
	YN2410_SpiSelfCheck();

#if Rx_mode
	YN2410_RxInit();
	/* printf("YN2410 ESB 接收模式初始化成功！\n"); */
#else
	YN2410_TxInit();
	Rf_Data_Buff_Init(Rf_data_buff);
	/* printf("YN2410 ESB 发送模式初始化成功！\n"); */
#endif

	while (1)
	{
#if Rx_mode
		if (Rf_Server_Rx_Ack(Rf_data_buff, Rf_ack_tx_buff, Rx_data_len))
		{
			printf("RX:");
			for (i = 0; i < Rx_data_len; i++)
			{
				printf(" %02X", Rf_data_buff[i]);
			}
			printf("\n");
		}

		/* 首次成功收包前，若连续超时 1000ms（> 1000 次，1ms/次）则重新初始化；收到过一次包后永久关闭 */
		if ((!rx_valid_packet_received) && (Rx_Irq_Cnt > YN2410_RX_IRQ_RESET_THRESHOLD))
		{
			YN2410_RxInit();
		}
#else
		memset(Rf_ack_rx_buff, 0, Rx_data_len);

		if (Rf_Server_Tx_Ack(Rf_data_buff, Rf_ack_rx_buff, Rx_data_len) && (yn2410_last_status & RX_DR_MASK))
		{
			printf("ACK:");
			for (i = 0; i < Rx_data_len; i++)
			{
				printf(" %02X", Rf_ack_rx_buff[i]);
			}
			printf("\n");
		}

		/* TX 连续未触发 IRQ 超时 > 20 次则重新初始化（该机制永久保留） */
		if (Tx_Irq_Cnt > YN2410_TX_IRQ_RESET_THRESHOLD)
		{
			YN2410_TxInit();
		}

		memset(Rf_data_buff, Tx_cnt, Rx_data_len);
		Tx_cnt++;
#endif
	}
}

/**
 * 功能：初始化首包测试发送数据缓冲区
 * 参数：data_buff 目标发送数据缓冲区指针
 * 返回值：无
 */
void Rf_Data_Buff_Init(u8 *data_buff)
{
	u8 i = 0;

	data_buff[0] = 0xAA;
	data_buff[1] = 0xBB;
	data_buff[2] = 0xCC;
	data_buff[3] = 0xDD;
	data_buff[4] = 0xEE;
	data_buff[5] = 0xFF;
	for (i = 6; i < Rx_data_len; i++)
	{
		data_buff[i] = 0x00;
	}
}
