#include "YN2410_Control.h"
#include "stdio.h"
#include <string.h>

unsigned char Rf_data_buff[20] = {0x00};
unsigned char Rf_ack_rx_buff[20] = {0x00};
unsigned char Rf_ack_tx_buff[20] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66};
unsigned int error_cnt = 0x00; /* 通信错误计数，供旧辅助接口使用。 */
u8 Tx_Irq_Cnt = 0;             /* TX 连续未触发 IRQ 超时计数，触发 IRQ 或重新初始化后清零。 */
u16 Rx_Irq_Cnt = 0;            /* RX 连续未收到包超时计数，收到包或重新初始化后清零。 */
u8 yn2410_last_status = 0;
u8 yn2410_last_fifo_status = 0;

unsigned char success_flag = 0x00; /* 接收成功标志。 */

u8 Rx_success_flag = 0x00;
u16 receive_error_cnt = 0x00;
u8 error_fifo_flag = 0x00;
u8 rx_valid_packet_received = 0; /* 只在首次正确收包时置位，永久关闭启动接收保护。 */
static u32 rx_wait_start_us = 0; /* 从接收初始化完成开始计时。 */

void YN2410_GpioInit(void)
{
	std_gpio_init_t gpio_config = {0};
	/* 使能 GPIOA 外设时钟。 */
	std_rcc_gpio_clk_enable(RCC_PERIPH_CLK_GPIOA);

	/* YN2410 控制引脚
		PA5		------> IRQ
		PA4     ------> CE
	*/

	gpio_config.pin = GPIO_PIN_5;
	gpio_config.mode = GPIO_MODE_INPUT;
	gpio_config.pull = GPIO_PULLUP;
	gpio_config.output_type = GPIO_OUTPUT_PUSHPULL;
	std_gpio_init(GPIOA, &gpio_config);

	gpio_config.pin = GPIO_PIN_4;
	gpio_config.mode = GPIO_MODE_OUTPUT;
	gpio_config.pull = GPIO_PULLDOWN;
	gpio_config.output_type = GPIO_OUTPUT_PUSHPULL;
	std_gpio_init(GPIOA, &gpio_config);

	/*
	 gpio_config.pin = GPIO_PIN_4;
	 gpio_config.mode = GPIO_MODE_INPUT;
	 gpio_config.pull = GPIO_NOPULL;
	 gpio_config.output_type = GPIO_OUTPUT_PUSHPULL;
	 std_gpio_init(GPIOA, &gpio_config);
	 */
}

/* 逻辑分析仪测试点：翻转 PC1 电平 */
static void TestPin_Toggle(void)
{
	static u8 level = 0;

	level ^= 1;
	if (level)
	{
		std_gpio_set_pin(TEST_PIN_PORT, TEST_PIN);
	}
	else
	{
		std_gpio_reset_pin(TEST_PIN_PORT, TEST_PIN);
	}
}

void YN2410_CeOn_By_Order(void)
{
	YN2410_Write_reg(CE_FSPI_ON, 0x00);
}

void YN2410_CeOff_By_Order(void)
{
	YN2410_Write_reg(CE_FSPI_OFF, 0x00);
}

/* ESB 发送（带自动重传与 ACK 载荷接收），使用 SPI 命令 CE */
u8 Rf_Server_Tx_Ack(u8 *tx_buff, u8 *ack_rx_buff, u8 data_len)
{
	u16 i = 0;
	u8 return_flag = 0;

	yn2410_last_status = 0;
	YN2410_Write_TxData(tx_buff, data_len);
	yn2410_last_fifo_status = YN2410_Read_FIFO_STATUS();	//debug

	YN2410_CeOn_By_Order();
	std_delayms(5);	//根据发送数据长度调整延时时间

	while (1)
	{
		if (std_gpio_get_input_pin(IRQ_PORT, IRQ_PIN) == 0)
		{
			return_flag = 1;
			Tx_Irq_Cnt = 0;
			error_cnt = 0;

			yn2410_last_status = YN2410_Read_reg(R_REGISTER + STATUS);

			yn2410_last_fifo_status = YN2410_Read_FIFO_STATUS();	//debug
			TestPin_Toggle(); //debug

			if ((yn2410_last_status & RX_DR_MASK) && (ack_rx_buff != NULL))
			{
				YN2410_Read_RxData(ack_rx_buff, data_len);
			}
			break;
		}

		if (i > YN2410_TX_IRQ_TIMEOUT_100US)
		{
			if (Tx_Irq_Cnt < 0xFF)
			{
				Tx_Irq_Cnt++;
			}
			break;
		}
		i++;
		std_delayus(100);
	}

	YN2410_ClearIrq();
	std_delayus(100);

	YN2410_CeOff_By_Order();
	std_delayus(100);

	YN2410_Clear_TxFifo();
	YN2410_Clear_RxFifo();

	return return_flag;
}

/* ESB 接收（预先装填 ACK 载荷并自动回发），使用 SPI 命令 CE */
u8 Rf_Server_Rx_Ack(u8 *rx_buff, u8 *ack_tx_buff, u8 data_len)
{
	u8 i = 0;
	u8 rev_flag = 0;

	yn2410_last_status = 0;
	YN2410_CeOff_By_Order();
	std_delayus(100);

	yn2410_last_fifo_status = YN2410_Read_FIFO_STATUS();//debug

	if (ack_tx_buff != NULL)
	{
		YN2410_Write_AckPayload(ack_tx_buff, data_len);
	}
	else
	{
		YN2410_Tx_Ack_set();
	}

	yn2410_last_fifo_status = YN2410_Read_FIFO_STATUS();	//debug

	YN2410_CeOn_By_Order();
	while (1)
	{
		if (std_gpio_get_input_pin(IRQ_PORT, IRQ_PIN) == 0)
		{
			std_delayms(1); /* 等待芯片自动回发 ACK 及载荷完成 */

			yn2410_last_status = YN2410_Read_reg(R_REGISTER + STATUS);

			if (yn2410_last_status & RX_DR_MASK)
			{
				rev_flag = 1;
				Rx_Irq_Cnt = 0;
				rx_valid_packet_received = 1; /* 首次正确收包后永久关闭 RX 超时复位机制 */
				error_cnt = 0;

				if (rx_buff != NULL)
				{
					YN2410_Read_RxData(rx_buff, data_len);
					std_delayus(50);
				}
			}
			else if (!rx_valid_packet_received && (Rx_Irq_Cnt < 0xFFFF))
			{
				Rx_Irq_Cnt++;
			}

			yn2410_last_fifo_status = YN2410_Read_FIFO_STATUS();	//debug
			break;
		}

		if (i > YN2410_RX_IRQ_TIMEOUT_100US)
		{
			if (!rx_valid_packet_received && (Rx_Irq_Cnt < 0xFFFF))
			{
				Rx_Irq_Cnt++;
			}

			break;
		}

		i++;
		std_delayus(100);
	}

	YN2410_ClearIrq();
	std_delayus(100);

	YN2410_CeOff_By_Order();
	std_delayus(100);

	YN2410_Clear_RxFifo();
	YN2410_Clear_TxFifo();

	return rev_flag;
}

void Rf_Server_Tx_IRQ(void)
{
	Rf_Server_Tx_Ack(Rf_data_buff, Rf_ack_rx_buff, Rx_data_len);
}

static void YN2410_TxCoreInit(void)
{
	unsigned char data_buff[20] = {0x00};

	YN2410_Write_reg(RST_FSPI_HOLD, 0x5A);
	std_delayms(2);

	YN2410_Write_reg(RST_FSPI_HOLD, 0xA5);
	std_delayms(2);

	YN2410_CeOff_By_Order();
	YN2410_Write_reg(FLUSH_TX, 0x00);
	YN2410_Write_reg(FLUSH_RX, 0x00);
	YN2410_ClearIrq();

	YN2410_Write_reg(ACTIVATE, 0x73);

	data_buff[0] = 0x43;
	data_buff[1] = 0x31;
	data_buff[2] = 0x40;
	data_buff[3] = 0xA0;
	data_buff[4] = 0xA3;
	data_buff[5] = 0x08;
	data_buff[6] = 0x00;
	YN2410_Write_buff(W_REGISTER + AFE, data_buff, 7);
	std_delayms(2);

	data_buff[0] = 0x18; /* 使能白化 */
	data_buff[1] = 0x55;
	data_buff[2] = 0x55;
	data_buff[3] = 0x55;
	data_buff[4] = 0x40 | lead_code_len; /* 1 字节前导码 */
	data_buff[5] = 0x1F;
	YN2410_Write_buff(W_REGISTER + MISC, data_buff, 6);
	std_delayms(2);

	data_buff[0] = 0xF2;
	data_buff[1] = 0x02;
	YN2410_Write_buff(0x95, data_buff, 2);

	data_buff[0] = 0xFC;
	data_buff[1] = 0x18;
	YN2410_Write_buff(0x95, data_buff, 2);

	YN2410_Write_reg(W_REGISTER + EN_AA, 0x01);
	YN2410_Write_reg(W_REGISTER + EN_RXADDR, 0x01);
	YN2410_Write_reg(W_REGISTER + SETUP_RETR, 0x3F); /* ARD=1000us, ARC=15 */
	YN2410_Write_reg(W_REGISTER + FEATURE, YN2410_FEATURE_CE_SEL); /* 命令 CE */
}

static void YN2410_RxCoreInit(void)
{
	unsigned char data_buff[20] = {0x00};

	YN2410_Write_reg(RST_FSPI_HOLD, 0x5A);
	std_delayms(2);

	YN2410_Write_reg(RST_FSPI_HOLD, 0xA5);
	std_delayms(2);

	/* 命令 CE + 256 字节 FIFO + 使能 ACK 带载荷 (0x3A) */
	YN2410_Write_reg(W_REGISTER + FEATURE, YN2410_FEATURE_CE_SEL | YN2410_FEATURE_FIFO_256 | YN2410_FEATURE_EN_ACK_PAY);

	YN2410_CeOff_By_Order();

	YN2410_Write_reg(FLUSH_TX, 0x00);
	YN2410_Write_reg(FLUSH_RX, 0x00);
	YN2410_ClearIrq();


	YN2410_Write_reg(ACTIVATE, 0x73);

	data_buff[0] = 0x43;
	data_buff[1] = 0x31;
	data_buff[2] = 0x40;
	data_buff[3] = 0xA0;
	data_buff[4] = 0xA3;
	data_buff[5] = 0x26;
	data_buff[6] = 0x00;
	YN2410_Write_buff(W_REGISTER + AFE, data_buff, 7);
	std_delayms(2);

	/* MISC：读-改-写，与参考 ESB RX 保持一致，并置位 bit0 (STB_MODE=1) 启用 STB3 */
	YN2410_Read_buff(R_REGISTER + MISC, data_buff, 7);
	data_buff[0] |= 0x11;	/* bit4: 使能白化, bit0: 启用 STB3 */
	data_buff[4] = (data_buff[4] & 0xF8) | lead_code_len;	// 1 字节前导码
	data_buff[6] = 0x60;
	YN2410_Write_buff(W_REGISTER + MISC, data_buff, 7);
	std_delayms(2);

	data_buff[0] = 0xF2;
	data_buff[1] = 0x02;
	YN2410_Write_buff(0x95, data_buff, 2);

	data_buff[0] = 0xFC;
	data_buff[1] = 0x18;
	YN2410_Write_buff(0x95, data_buff, 2);

	YN2410_Write_reg(W_REGISTER + EN_AA, 0x01);
	YN2410_Write_reg(W_REGISTER + EN_RXADDR, 0x01);
	YN2410_Write_reg(W_REGISTER + SETUP_RETR, 0x3F); // ARD=1000us, ARC=15

	/* LLAYER：读-改-写，RX_TIMEOUT = 0x17F + 1 = 384us */
	YN2410_Read_buff(R_REGISTER + LLAYER, data_buff, 19);
	data_buff[7] = 0x7F;
	data_buff[8] = (data_buff[8] & 0xF0) | 0x01;
	YN2410_Write_buff(W_REGISTER + LLAYER, data_buff, 19);


}

/* ESB 发送模式完整初始化（与参考 BMR710_Ack_Tx 一致，改用命令 CE） */
void YN2410_TxInit(void)
{
	YN2410_TxCoreInit();
	YN2410_Set_address(YN2410_ADDR_LEN);
	YN2410_Set_Rate(Rate_1M);
	YN2410_Set_Data_len(Rx_data_len);
	YN2410_Set_Channel(YN2410_RF_CHANNEL);
	std_delayms(10);
	YN2410_Set_TxMode();
	Tx_Irq_Cnt = 0;
}

/* ESB 接收模式完整初始化（与参考 BMR710_Rx_ACK 一致，改用命令 CE） */
void YN2410_RxInit(void)
{
	YN2410_RxCoreInit();
	YN2410_Set_address(YN2410_ADDR_LEN);
	YN2410_Set_Rate(Rate_1M);
	YN2410_Set_Data_len(Rx_data_len);
	YN2410_Set_Channel(YN2410_RF_CHANNEL);
	YN2410_Set_RxMode();
	Rx_Irq_Cnt = 0;
	rx_wait_start_us = get_system_time_us();
}

/* 在接收处理之后调用，让超时边界收到的正确包优先关闭保护。 */
void YN2410_RxStartupCheck(void)
{
	if (rx_valid_packet_received)
	{
		return;
	}

	/* 无符号差值兼容微秒计时器回绕。 */
	if ((u32)(get_system_time_us() - rx_wait_start_us) >= YN2410_RX_STARTUP_TIMEOUT_US)
	{
		YN2410_RxInit();
	}
}

u8 Rf_Server_Rx_ON_DieWait_1(void)
{

	if (std_gpio_get_input_pin(IRQ_PORT, IRQ_PIN) == 0)
	{
		if (YN2410_Check_Data_ReceiveSuccess())
		{
			rx_valid_packet_received = 1; /* 正确收到一次，此后不再因接收超时重置。 */

#if dedug_mode
			TestPin_Toggle(); /* 发包完成（IRQ 拉低）时翻转 PC1 */
#endif
			YN2410_Read_RxData(Rf_data_buff, Rx_data_len);
		}

#if dedug_mode
		else
		{
			receive_error_cnt++;
			error_fifo_flag = YN2410_Read_FIFO_STATUS();
			printf("data is error   %d\n\n\n\n\n", error_fifo_flag);
		}
#endif

		YN2410_ClearIrq();

		YN2410_Write_reg(CE_FSPI_OFF, 0x00);
		std_delayus(100);
		YN2410_Write_reg(CE_FSPI_ON, 0x00);
		std_delayus(100);
		return 1;
	}

	return 0;
}

void Rf_Server_Rx_wait(void)
{
	u8 i = 0;
	YN2410_Tx_Ack_set();
	YN2410_Write_reg(CE_FSPI_ON, 0x00);
	std_delayus(100);
	while (1)
	{
		if ((std_gpio_get_input_pin(IRQ_PORT, IRQ_PIN) == 0) || (i > iqr_cnt))
		{
			if (std_gpio_get_input_pin(IRQ_PORT, IRQ_PIN) == 0)
			{
				Rx_success_flag = 1;
				if (YN2410_Check_Data_ReceiveSuccess())
				{
					rx_valid_packet_received = 1;
				}
				error_cnt = 0;
			}
			else
			{
				Rx_success_flag = 0;
			}

			break;
		}
		i++;
		std_delayus(100);
	}

	YN2410_ClearIrq();
	std_delayus(100);
	YN2410_Clear_RxFifo();
	YN2410_Clear_TxFifo();
	YN2410_Write_reg(CE_FSPI_OFF, 0x00);
	std_delayus(100);
}

void YN2410_ClearIrq(void)
{
	unsigned char IrqData_buff[5] = {0x00};

	YN2410_Read_buff(R_REGISTER + IRQ_RPD, IrqData_buff, 5);
	IrqData_buff[4] = 0xFF;
	YN2410_Write_buff(W_REGISTER + IRQ_RPD, IrqData_buff, 5);

	YN2410_Write_reg(W_REGISTER + STATUS, 0x70);
}

u8 YN2410_Get_Order_success(void)
{
	unsigned char IrqData_buff[5] = {0x00};

	YN2410_Read_buff(R_REGISTER + IRQ_RPD, IrqData_buff, 5);

	if (IrqData_buff[4] & 0x20)
	{
		return 1;
	}
	return 0;
}

u8 YN2410_Check_Data_ReceiveSuccess(void)
{
	u8 flag_status = 0xff;
	flag_status = YN2410_Read_reg(R_REGISTER + STATUS);
	if (flag_status & 0x40)
	{
		return 1;
	}
	return 0;
}

u8 YN2410_Get_RxFifo_Number(void)
{
	u8 num = 0x00;
	num = YN2410_Read_reg(R_RX_PL_WID);
	return num;
}

u8 YN2410_Read_FIFO_STATUS(void)
{
	u8 fifo_status = 0x00;
	fifo_status = YN2410_Read_reg(R_REGISTER + FIFO_STATUS);
	return fifo_status;
}

u8 YN2410_Check_Order_Flag(void)
{
	unsigned char IrqData_buff[5] = {0x00};
	YN2410_Write_buff(W_REGISTER + IRQ_RPD, IrqData_buff, 5);
	if (IrqData_buff[4] &= 0x20)
	{
		IrqData_buff[4] = 0xFF;
		YN2410_Write_buff(W_REGISTER + IRQ_RPD, IrqData_buff, 5);
		return 1;
	}
	return 0;
}

void YN2410_Set_RxMode(void)
{
	/* 先进入 STB1 (PWR_UP=1, EN_PM=0) 等待晶振起振，再置位 EN_PM=1 (0xBF) 切换至 STB3 */
	YN2410_Write_reg(W_REGISTER + CONFIG, 0x3F);
	std_delayms(5);
	YN2410_Write_reg(W_REGISTER + CONFIG, 0xBF); /* EN_PM=1: 进入 STB3，需等待 >50us 再跳转其它模式 */
	std_delayms(1);
}

void YN2410_Set_TxMode(void)
{
	/* ESB PTX：2 字节 CRC，PWR_UP=1，PRIM_RX=0，屏蔽 RX_DR 中断（MASK_RX_DR=1），开放 TX_DS / MAX_RT 中断 */
	YN2410_Write_reg(W_REGISTER + CONFIG, 0x4E);
	std_delayms(10);
}

void YN2410_Set_SleepMode(void)
{
	YN2410_Write_reg(W_REGISTER + CONFIG, 0x00);
}

void YN2410_Set_Rate(u8 Rate)
{
	YN2410_Write_reg(W_REGISTER + RF_SETUP, Rate);
}

void YN2410_Set_Data_len(u8 len)
{
	YN2410_Write_reg(W_REGISTER + RX_PW_P0, len);
}

void YN2410_Write_AckPayload(u8 *databuff, u8 datalen)
{
	YN2410_Write_buff(W_ACK_PAYLOAD, databuff, datalen);
}

void YN2410_Tx_Ack_set(void)
{
	unsigned char data_buff[Rx_data_len] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee};
	YN2410_Write_AckPayload(data_buff, Rx_data_len);
}

void YN2410_Set_address(u8 address_len)
{
	unsigned char data_buff[5] = {0x00};

	if (address_len == 4)
	{
		YN2410_Write_reg(W_REGISTER + SETUP_AW, 0x02);
		YN2410_Write_reg(W_REGISTER + MODEM, 0x1e);
	}
	else if (address_len == 5)
	{
		YN2410_Write_reg(W_REGISTER + SETUP_AW, 0x03);
		YN2410_Write_reg(W_REGISTER + MODEM, 0x26);
	}
	else if (address_len == 3)
	{
		YN2410_Write_reg(W_REGISTER + SETUP_AW, 0x01);
		YN2410_Write_reg(W_REGISTER + MODEM, 0x16);
	}

	data_buff[0] = exchange_address_1;
	data_buff[1] = exchange_address_2;
	data_buff[2] = exchange_address_3;
	data_buff[3] = exchange_address_4;

	data_buff[4] = exchange_address_5;

	YN2410_Write_buff(W_REGISTER + TX_ADDR, data_buff, address_len);

	YN2410_Write_buff(W_REGISTER + RX_ADDR_P0, data_buff, address_len);
}
u8 YN2410_check_FIFO_STATUS(void)
{
	u8 flag = 0;
	flag = YN2410_Read_reg(R_REGISTER + FIFO_STATUS);
	return flag;
}
void YN2410_Set_Channel(u8 channel)
{
	YN2410_Write_reg(W_REGISTER + RF_CH, channel);
}

void YN2410_Clear_TxFifo(void)
{
	YN2410_Write_reg(FLUSH_TX, 0x00);
}

void YN2410_Clear_RxFifo(void)
{
	YN2410_Write_reg(FLUSH_RX, 0x00);
}

void YN2410_Read_RxData(u8 *databuff, u8 datalen)
{
	YN2410_Read_buff(R_RX_PAYLOAD, databuff, datalen);
}

void YN2410_Read_RxData_buff(u8 *databuff, u8 datalen, u8 data_header)
{
	u8 i = 0;
	for (i = 0; i < datalen; i++)
	{
		YN2410_Read_buff(R_RX_PAYLOAD, databuff, 1);
		if (databuff[0] == data_header)
		{
			YN2410_Read_buff(R_RX_PAYLOAD, databuff, datalen);
			break;
		}
	}
}

void YN2410_Write_TxData(u8 *databuff, u8 datalen)
{
	YN2410_Write_buff(W_TX_PAYLOAD, databuff, datalen);
}

void YN2410_Write_TxData_NoAck(u8 *databuff, u8 datalen)
{
	YN2410_Write_buff(W_TX_PAYLOAD_NOACK, databuff, datalen);
}



/* SPI 自检：向 RX_ADDR_P0 (0x0A) 写入 AA BB CC DD EE 并回读比对，不一致则延时 450ms 重试 */
void YN2410_SpiSelfCheck(void)
{
	u8 write_buff[5] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE};
	u8 read_buff[5] = {0x00};

	while (1)
	{
		memset(read_buff, 0x00, sizeof(read_buff));
		YN2410_Write_buff(W_REGISTER + RX_ADDR_P0, write_buff, 5);
		YN2410_Read_buff(R_REGISTER + RX_ADDR_P0, read_buff, 5);

		if (memcmp(write_buff, read_buff, 5) == 0)
		{
			break;
		}

		std_delayms(450);
	}
}

void YN2410_init(void)
{
	YN2410_TxCoreInit();
}

/* 接收打印：帧头为 0x42，data11 为 data0～data10 的异或校验值。 */
void printf_Rx_Successful_Tx(u8 *data_buff, u8 datalen)
{
	int i = 0;
	static u32 last_tx_time_us = 0;
	static u8 has_last_tx_time = 0;
	u32 current_time_us = 0;
	u32 interval_time_us = 0;
	u8 is_first_packet = 0;
	u8 checksum = 0;

	if (datalen < 12)
	{
		return;
	}

	/* 与 Rf_Data_Buff_Init 的发送校验规则保持一致。 */
	for (i = 0; i < 11; i++)
	{
		checksum ^= data_buff[i];
	}

	if ((data_buff[0] == 0x42) && (checksum == data_buff[11]))
	{
		current_time_us = get_system_time_us();
		is_first_packet = (has_last_tx_time == 0);

		if (!is_first_packet)
		{
			interval_time_us = current_time_us - last_tx_time_us;
		}
		last_tx_time_us = current_time_us;

		has_last_tx_time = 1;

#if debug_mode
		for (i = 0; i < 12; i++)
		{
			printf("0x%X ", data_buff[i]);
		}
#endif

		if (is_first_packet)
		{
			printf("    interval:first");
		}
		else
		{
			printf("    %lu us", interval_time_us);
		}
		printf("\n\n\n");
		success_flag = 0;
	}
}
