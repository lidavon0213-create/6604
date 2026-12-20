/************************************************************************************************/
/**
 * 文件：main.c
 * 说明：YN2410 / BMR710 ESB 模式（自动应答 + ACK 带载荷 + 命令 CE）SDK 参考接入示例。
 *
 * 接入步骤：
 *   1. 初始化主控时钟、微秒时基（get_system_time_us）、延时函数与串口；
 *   2. 调用 YN2410_GpioInit() 初始化 IRQ / CE 引脚，并等待芯片上电稳定；
 *   3. 调用 YN2410_SpiSelfCheck() 验证 SPI 通信正常；
 *   4. 按角色调用 YN2410_RxInit()（接收端）或 YN2410_TxInit()（发送端）；
 *   5. 主循环中轮询 Rf_Server_Rx_Ack() + YN2410_RxSelfRecoveryCheck()，或 Rf_Server_Tx_Ack() + YN2410_TxSelfRecoveryCheck()。
 */
/************************************************************************************************/

/*------------------------------------------头文件引用------------------------------------------*/
#include "main.h"
#include "stdio.h"
#include <string.h>
#include "YN2410.h"
#include "YN2410_Control.h"

/* 编译角色切换：1 = ESB 接收端（自动回发 ACK 载荷），0 = ESB 发送端（发送并接收 ACK 载荷） */
#define Rx_mode 0

/*------------------------------------------全局变量--------------------------------------------*/
u8 irq_status = 0x00; /* 外部按键中断标志 */
u32 Tx_cnt = 0x00;    /* TX 压测 32 位递增包序号（挂一晚上不回绕） */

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
 * 功能：程序主入口，演示 YN2410/BMR710 ESB 模式的完整初始化与收发主循环
 * 参数：无
 * 返回值：int（主循环永不返回）
 */
int main(void)
{
	u8 i = 0;

	/* 1. 主控基础外设与微秒时基初始化 */
	system_clock_config();
	systick_timebase_init();
	std_delay_init();

	gpio_init();
	YN2410_GpioInit();
	uart_init();
	bsp_uart_set_half_duplex(UART1);

	/* 2. 等待射频芯片上电稳定并执行 SPI 读写自检 */
	std_delayms(450);
	YN2410_SpiSelfCheck();

	/* 3. 按当前编译角色完成射频初始化 */
#if Rx_mode
	YN2410_RxInit();
#else
	YN2410_TxInit();
	Rf_Data_Buff_Init(Rf_data_buff);
#endif

	printf("YN2410 is success\n");

	/* 4. 主业务收发与自恢复循环 */
	while (1)
	{
#if Rx_mode
		/* 非阻塞轮询收包：收到有效包后将前 6 字节更新为下一包的 ACK 载荷 */
		if (Rf_Server_Rx_Ack(Rf_data_buff, Rf_ack_tx_buff, Rx_data_len))
		{
			memcpy(Rf_ack_tx_buff, Rf_data_buff, 6);
			memset(&Rf_ack_tx_buff[6], 0x00, Rx_data_len - 6);

			printf("RX:");
			for (i = 0; i < Rx_data_len; i++)
			{
				printf(" %02X", Rf_data_buff[i]);
			}
			printf("\n");
		}

		/* 每隔 3 秒固定周期检查接收状态，异常时自动重新初始化 */
		YN2410_RxSelfRecoveryCheck();
#else
		/* 清空上次 ACK 接收缓冲并发送一包数据，收到 ACK 载荷则串口打印 */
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

		/* 每隔 3 秒固定周期检查 CONFIG 是否仍为 0x4E，异常时先做 SPI 自检再重新初始化 */
		YN2410_TxSelfRecoveryCheck();

		/* 递增 32 位包序号并按 10ms 间隔发送下一包 */
		Tx_cnt++;
		Rf_Data_Buff_Init(Rf_data_buff);
		std_delayms(10);
#endif
	}
}

/**
 * 功能：按压测格式填充 TX 发送缓冲区（前 2 字节帧头 AA 55 + 4 字节大端 u32 Tx_cnt，其余清零）
 * 参数：data_buff 目标发送数据缓冲区指针
 * 返回值：无
 */
void Rf_Data_Buff_Init(u8 *data_buff)
{
	data_buff[0] = 0xAA;
	data_buff[1] = 0x55;
	data_buff[2] = (u8)((Tx_cnt >> 24) & 0xFF);
	data_buff[3] = (u8)((Tx_cnt >> 16) & 0xFF);
	data_buff[4] = (u8)((Tx_cnt >> 8) & 0xFF);
	data_buff[5] = (u8)(Tx_cnt & 0xFF);
	if (Rx_data_len > 6)
	{
		memset(&data_buff[6], 0x00, Rx_data_len - 6);
	}
}
