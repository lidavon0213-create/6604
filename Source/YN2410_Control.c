#include "YN2410_Control.h"
#include "stdio.h"
#include <string.h>

unsigned char Rf_data_buff[20] = {0x00};
unsigned char Rf_ack_rx_buff[20] = {0x00};
unsigned char Rf_ack_tx_buff[20] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66};
unsigned int error_cnt = 0x00;   /* 通信错误计数，供旧辅助接口使用 */
u8 Tx_Irq_Cnt = 0;               /* TX 连续未触发 IRQ 超时计数，触发 IRQ 或重新初始化后清零 */
u16 Rx_Irq_Cnt = 0;              /* RX 非阻塞轮询超时计数，收到有效包或重新初始化后清零 */
u8 yn2410_last_status = 0;       /* 最近一次读取到的 STATUS 寄存器值 */
u8 yn2410_last_fifo_status = 0;  /* 最近一次读取到的 FIFO_STATUS 寄存器值 */

unsigned char success_flag = 0x00; /* 接收成功标志 */

u8 Rx_success_flag = 0x00;
u16 receive_error_cnt = 0x00;
u8 error_fifo_flag = 0x00;
u8 rx_valid_packet_received = 0; /* 本次初始化后是否已收到有效数据：1=已收到，0=未收到 */
static u32 rx_wait_start_us = 0; /* RX 3 秒固定周期自恢复计时起点 */
static u8 last_ack_tx_buff[20] = {0x00};
static u8 last_ack_tx_len = 0;

/**
 * 功能：初始化 YN2410/BMR710 控制引脚（PA5=IRQ 上拉输入，PA4=CE 推挽输出）
 * 参数：无
 * 返回值：无
 */
void YN2410_GpioInit(void)
{
	std_gpio_init_t gpio_config = {0};

	/* 使能 GPIOA 外设时钟 */
	std_rcc_gpio_clk_enable(RCC_PERIPH_CLK_GPIOA);

	/* YN2410 控制引脚：PA5 -> IRQ，PA4 -> CE */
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
}

/**
 * 功能：翻转逻辑分析仪测试点引脚 PC1 的输出电平
 * 参数：无
 * 返回值：无
 */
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

/**
 * 功能：通过 SPI 命令 CE_FSPI_ON 开启芯片射频使能
 * 参数：无
 * 返回值：无
 */
void YN2410_CeOn_By_Order(void)
{
	YN2410_Write_reg(CE_FSPI_ON, 0x00);
}

/**
 * 功能：通过 SPI 命令 CE_FSPI_OFF 关闭芯片射频使能
 * 参数：无
 * 返回值：无
 */
void YN2410_CeOff_By_Order(void)
{
	YN2410_Write_reg(CE_FSPI_OFF, 0x00);
}

/**
 * 功能：执行 ESB 模式数据发送（自动重传并接收 ACK 载荷），使用 SPI 命令 CE
 * 参数：tx_buff 待发送数据缓冲区指针；ack_rx_buff ACK 载荷接收缓冲区指针（可为 NULL）；data_len 数据长度
 * 返回值：1 表示硬件触发了 IRQ，0 表示等待 IRQ 超时
 */
u8 Rf_Server_Tx_Ack(u8 *tx_buff, u8 *ack_rx_buff, u8 data_len)
{
	u16 i = 0;
	u8 return_flag = 0;

	yn2410_last_status = 0;
	YN2410_Write_TxData(tx_buff, data_len);
	yn2410_last_fifo_status = YN2410_Read_FIFO_STATUS(); /* 调试状态记录 */

	YN2410_CeOn_By_Order();
	std_delayms(5); /* 根据发送数据长度调整初始等待时间 */

	while (1)
	{
		if (std_gpio_get_input_pin(IRQ_PORT, IRQ_PIN) == 0)
		{
			return_flag = 1;
			Tx_Irq_Cnt = 0;
			error_cnt = 0;

			yn2410_last_status = YN2410_Read_reg(R_REGISTER + STATUS);
			yn2410_last_fifo_status = YN2410_Read_FIFO_STATUS(); /* 调试状态记录 */
			TestPin_Toggle();                                    /* 调试测试点翻转 */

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

/**
 * 功能：检测传入的 ACK 载荷相对上次缓存是否发生变化，有变化则更新缓存
 * 参数：ack_tx_buff 待回复的 ACK 载荷缓冲区指针；data_len 载荷长度
 * 返回值：1 表示 ACK 载荷已变化并更新缓存，0 表示无变化或参数无效
 */
static u8 YN2410_CheckAndUpdateAckCache(u8 *ack_tx_buff, u8 data_len)
{
	if ((ack_tx_buff != NULL) && (data_len > 0) && (data_len <= sizeof(last_ack_tx_buff)))
	{
		if ((data_len != last_ack_tx_len) || (memcmp(last_ack_tx_buff, ack_tx_buff, data_len) != 0))
		{
			memcpy(last_ack_tx_buff, ack_tx_buff, data_len);
			last_ack_tx_len = data_len;
			return 1;
		}
	}

	return 0;
}

/**
 * 功能：统一执行命令 CE 关闭、按需清 RX FIFO、按需清 TX FIFO 并重装 ACK 载荷，最后重新开启命令 CE
 * 参数：clear_rx_fifo 非 0 时清空 RX FIFO；reload_ack 非 0 时清空 TX FIFO 并重装缓存的 ACK 载荷
 * 返回值：无
 */
static void YN2410_ReloadRxAckAndCe(u8 clear_rx_fifo, u8 reload_ack)
{
	YN2410_CeOff_By_Order();
	std_delayus(100);

	if (clear_rx_fifo)
	{
		YN2410_Clear_RxFifo();
	}

	if (reload_ack)
	{
		YN2410_Clear_TxFifo();
		if (last_ack_tx_len > 0)
		{
			YN2410_Write_AckPayload(last_ack_tx_buff, last_ack_tx_len);
		}
	}

	YN2410_CeOn_By_Order();
	std_delayus(100);
}

/**
 * 功能：执行 ESB 非阻塞接收（触发 IRQ 即清 RX FIFO 并重启 CE；仅收到有效包或 ACK 变化时刷新 ACK 载荷）
 * 参数：rx_buff 接收数据缓冲区指针；ack_tx_buff 待回复的 ACK 载荷缓冲区指针；data_len 数据长度
 * 返回值：1 表示成功收到有效数据包，0 表示当前未收到有效包
 */
u8 Rf_Server_Rx_Ack(u8 *rx_buff, u8 *ack_tx_buff, u8 data_len)
{
	u8 rev_flag = 0;
	u8 irq_triggered = 0;
	u8 ack_changed = YN2410_CheckAndUpdateAckCache(ack_tx_buff, data_len);

	if (std_gpio_get_input_pin(IRQ_PORT, IRQ_PIN) == 0)
	{
		irq_triggered = 1;
		yn2410_last_status = YN2410_Read_reg(R_REGISTER + STATUS);
		if (yn2410_last_status & RX_DR_MASK)
		{
			std_delayms(1); /* 等待芯片自动回发 ACK 及载荷完成 */
			rev_flag = 1;
			rx_valid_packet_received = 1; /* 标记本次初始化后已收到有效数据，不重置 3 秒固定周期计时 */

			if (rx_buff != NULL)
			{
				YN2410_Read_RxData(rx_buff, data_len);
				std_delayus(50);
			}
		}

		yn2410_last_fifo_status = YN2410_Read_FIFO_STATUS(); /* 调试状态记录 */
		YN2410_ClearIrq();
		std_delayus(100);
	}

	/* 触发 IRQ 时重启 CE 并清 RX FIFO；仅在收到有效包或 ACK 更新时清 TX FIFO 并重装 ACK 载荷 */
	if (irq_triggered || ack_changed)
	{
		YN2410_ReloadRxAckAndCe(irq_triggered, (rev_flag || ack_changed));
	}

	return rev_flag;
}

/**
 * 功能：兼容旧发送接口，转发调用 ESB 带应答发送函数
 * 参数：无
 * 返回值：无
 */
void Rf_Server_Tx_IRQ(void)
{
	Rf_Server_Tx_Ack(Rf_data_buff, Rf_ack_rx_buff, Rx_data_len);
}

/**
 * 功能：执行 ESB 发送模式核心寄存器复位与底层射频参数初始化
 * 参数：无
 * 返回值：无
 */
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
	YN2410_Write_reg(W_REGISTER + SETUP_RETR, 0x3F);               /* ARD=1000us, ARC=15 */
	YN2410_Write_reg(W_REGISTER + FEATURE, YN2410_FEATURE_CE_SEL); /* 命令 CE */
}

/**
 * 功能：执行 ESB 接收模式核心寄存器复位与底层射频参数初始化（启用命令 CE、256 字节 FIFO、ACK 载荷与 STB3）
 * 参数：无
 * 返回值：无
 */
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
	data_buff[0] |= 0x11;                                 /* bit4: 使能白化，bit0: 启用 STB3 */
	data_buff[4] = (data_buff[4] & 0xF8) | lead_code_len; /* 1 字节前导码 */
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
	YN2410_Write_reg(W_REGISTER + SETUP_RETR, 0x3F); /* ARD=1000us, ARC=15 */

	/* LLAYER：读-改-写，RX_TIMEOUT = 0x17F + 1 = 384us */
	YN2410_Read_buff(R_REGISTER + LLAYER, data_buff, 19);
	data_buff[7] = 0x7F;
	data_buff[8] = (data_buff[8] & 0xF0) | 0x01;
	data_buff[18] = 0xFE;
	YN2410_Write_buff(W_REGISTER + LLAYER, data_buff, 19);
}

/**
 * 功能：执行 ESB 发送模式完整初始化（地址、速率、载荷长度、信道与 PTX 模式）
 * 参数：无
 * 返回值：无
 */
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

/**
 * 功能：执行 ESB 接收模式完整初始化（进入 STB3 并开启命令 CE；重置自恢复状态与 3 秒固定周期计时）
 * 参数：无
 * 返回值：无
 */
void YN2410_RxInit(void)
{
	YN2410_RxCoreInit();
	YN2410_Set_address(YN2410_ADDR_LEN);
	YN2410_Set_Rate(Rate_1M);
	YN2410_Set_Data_len(Rx_data_len);
	YN2410_Set_Channel(YN2410_RF_CHANNEL);
	YN2410_Set_RxMode();

	/* 命令 CE 启动接收，并清空本地 ACK 缓存标记确保复位后能重新装填 TX FIFO */
	YN2410_CeOff_By_Order();
	std_delayus(100);
	last_ack_tx_len = 0;
	YN2410_CeOn_By_Order();
	std_delayus(100);

	Rx_Irq_Cnt = 0;
	rx_valid_packet_received = 0; /* 每次初始化或异常恢复后均回到“未收到过有效数据”状态 */
	rx_wait_start_us = get_system_time_us();
}

/**
 * 功能：RF 接收 3 秒固定周期自恢复检查（未收过有效包直接重初始化；已收过有效包则校验 CONFIG 是否为 0xBF）
 * 参数：无
 * 返回值：无
 */
void YN2410_RxSelfRecoveryCheck(void)
{
	u8 config_val = 0;

	/* 无符号差值兼容微秒计时器回绕，固定每 3 秒检查一次，中途收到数据不重新计时 */
	if ((u32)(get_system_time_us() - rx_wait_start_us) < YN2410_RX_CHECK_PERIOD_US)
	{
		return;
	}

	if (!rx_valid_packet_received)
	{
		/* 情况 1：还没收到过有效数据，直接重新初始化 RF 芯片并重新开始 3 秒计时 */
		YN2410_RxInit();
	}
	else
	{
		/* 情况 2：已经收到过有效数据，读取 CONFIG 寄存器确认是否仍为 0xBF */
		config_val = YN2410_Read_reg(R_REGISTER + CONFIG);
		if (config_val == YN2410_RX_CONFIG_EXPECTED)
		{
			/* 芯片工作正常，不做初始化，推进下一轮 3 秒固定周期 */
			rx_wait_start_us = get_system_time_us();
		}
		else
		{
			/* 配置寄存器异常，立即重新初始化 RF 芯片并回到情况 1 */
			YN2410_RxInit();
		}
	}
}

/**
 * 功能：旧版接收启动超时保护检测，超过设定微秒数未收到有效包则重新初始化接收
 * 参数：无
 * 返回值：无
 */
void YN2410_RxStartupCheck(void)
{
	if (rx_valid_packet_received)
	{
		return;
	}

	/* 无符号差值兼容微秒计时器回绕 */
	if ((u32)(get_system_time_us() - rx_wait_start_us) >= YN2410_RX_STARTUP_TIMEOUT_US)
	{
		YN2410_RxInit();
	}
}

/**
 * 功能：旧版非阻塞接收轮询接口（检测 IRQ 后读取数据并重启命令 CE）
 * 参数：无
 * 返回值：1 表示本次检测到 IRQ 并已处理，0 表示未检测到 IRQ
 */
u8 Rf_Server_Rx_ON_DieWait_1(void)
{
	if (std_gpio_get_input_pin(IRQ_PORT, IRQ_PIN) == 0)
	{
		if (YN2410_Check_Data_ReceiveSuccess())
		{
			rx_valid_packet_received = 1; /* 正确收到一次，此后不再因接收超时重置 */

#if dedug_mode
			TestPin_Toggle(); /* 中断拉低时翻转 PC1 */
#endif
			YN2410_Read_RxData(Rf_data_buff, Rx_data_len);
		}
#if dedug_mode
		else
		{
			receive_error_cnt++;
			error_fifo_flag = YN2410_Read_FIFO_STATUS();
			printf("接收数据异常，FIFO状态：%d\n\n\n\n\n", error_fifo_flag);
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

/**
 * 功能：旧版带超时等待的接收辅助函数
 * 参数：无
 * 返回值：无
 */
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

/**
 * 功能：清除 YN2410/BMR710 的 IRQ_RPD 扩展中断及 STATUS 中断标志位
 * 参数：无
 * 返回值：无
 */
void YN2410_ClearIrq(void)
{
	unsigned char IrqData_buff[5] = {0x00};

	YN2410_Read_buff(R_REGISTER + IRQ_RPD, IrqData_buff, 5);
	IrqData_buff[4] = 0xFF;
	YN2410_Write_buff(W_REGISTER + IRQ_RPD, IrqData_buff, 5);

	YN2410_Write_reg(W_REGISTER + STATUS, 0x70);
}

/**
 * 功能：读取 IRQ_RPD 寄存器判断是否收到指定命令标志
 * 参数：无
 * 返回值：1 表示标志位有效，0 表示未置位
 */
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

/**
 * 功能：读取 STATUS 寄存器检查 RX_DR 接收成功标志位
 * 参数：无
 * 返回值：1 表示已收到有效数据，0 表示未收到
 */
u8 YN2410_Check_Data_ReceiveSuccess(void)
{
	u8 flag_status = 0xFF;

	flag_status = YN2410_Read_reg(R_REGISTER + STATUS);
	if (flag_status & 0x40)
	{
		return 1;
	}
	return 0;
}

/**
 * 功能：通过 R_RX_PL_WID 命令读取 RX FIFO 顶部有效载荷长度
 * 参数：无
 * 返回值：RX FIFO 顶部数据包字节数
 */
u8 YN2410_Get_RxFifo_Number(void)
{
	u8 num = 0x00;

	num = YN2410_Read_reg(R_RX_PL_WID);
	return num;
}

/**
 * 功能：读取 FIFO_STATUS 寄存器数值
 * 参数：无
 * 返回值：FIFO_STATUS 寄存器 8 位状态值
 */
u8 YN2410_Read_FIFO_STATUS(void)
{
	u8 fifo_status = 0x00;

	fifo_status = YN2410_Read_reg(R_REGISTER + FIFO_STATUS);
	return fifo_status;
}

/**
 * 功能：检查并清除 IRQ_RPD 命令中断标志（旧辅助接口）
 * 参数：无
 * 返回值：1 表示标志位曾置位并已清除，0 表示未置位
 */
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

/**
 * 功能：配置芯片进入 PRX 模式并按规格书时序切入 STB3 待机模式
 * 参数：无
 * 返回值：无
 */
void YN2410_Set_RxMode(void)
{
	/* 先进入 STB1 (PWR_UP=1, EN_PM=0) 等待晶振起振，再置位 EN_PM=1 (0xBF) 切换至 STB3 */
	YN2410_Write_reg(W_REGISTER + CONFIG, 0x3F);
	std_delayms(5);
	YN2410_Write_reg(W_REGISTER + CONFIG, 0xBF); /* EN_PM=1: 进入 STB3，需等待 > 50us 再跳转其它模式 */
	std_delayms(1);
}

/**
 * 功能：配置芯片进入 ESB PTX 发送模式（2 字节 CRC，屏蔽 RX_DR 引脚中断，开放 TX_DS 与 MAX_RT 中断）
 * 参数：无
 * 返回值：无
 */
void YN2410_Set_TxMode(void)
{
	/* ESB PTX：2 字节 CRC，PWR_UP=1，PRIM_RX=0，屏蔽 RX_DR 中断（MASK_RX_DR=1），开放 TX_DS / MAX_RT 中断 */
	YN2410_Write_reg(W_REGISTER + CONFIG, 0x4E);
	std_delayms(10);
}

/**
 * 功能：配置芯片进入掉电休眠模式
 * 参数：无
 * 返回值：无
 */
void YN2410_Set_SleepMode(void)
{
	YN2410_Write_reg(W_REGISTER + CONFIG, 0x00);
}

/**
 * 功能：配置空中传输速率与发射功率
 * 参数：Rate 写入 RF_SETUP 寄存器的速率及功率配置字
 * 返回值：无
 */
void YN2410_Set_Rate(u8 Rate)
{
	YN2410_Write_reg(W_REGISTER + RF_SETUP, Rate);
}

/**
 * 功能：配置通道 0 的固定有效载荷字节长度
 * 参数：len 通道 0 接收数据字节长度
 * 返回值：无
 */
void YN2410_Set_Data_len(u8 len)
{
	YN2410_Write_reg(W_REGISTER + RX_PW_P0, len);
}

/**
 * 功能：向通道 0 写入随 ACK 回发的有效载荷数据
 * 参数：databuff ACK 载荷数据缓冲区指针；datalen 写入字节长度
 * 返回值：无
 */
void YN2410_Write_AckPayload(u8 *databuff, u8 datalen)
{
	YN2410_Write_buff(W_ACK_PAYLOAD, databuff, datalen);
}

/**
 * 功能：向通道 0 写入默认测试 ACK 载荷数据
 * 参数：无
 * 返回值：无
 */
void YN2410_Tx_Ack_set(void)
{
	unsigned char data_buff[Rx_data_len] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE};

	YN2410_Write_AckPayload(data_buff, Rx_data_len);
}

/**
 * 功能：配置射频通信地址宽度、同步阈值以及 TX_ADDR / RX_ADDR_P0 地址
 * 参数：address_len 地址长度（支持 3、4 或 5 字节）
 * 返回值：无
 */
void YN2410_Set_address(u8 address_len)
{
	unsigned char data_buff[5] = {0x00};

	if (address_len == 4)
	{
		YN2410_Write_reg(W_REGISTER + SETUP_AW, 0x02);
		YN2410_Write_reg(W_REGISTER + MODEM, 0x1E);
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

/**
 * 功能：读取芯片 FIFO_STATUS 寄存器状态（旧辅助接口）
 * 参数：无
 * 返回值：FIFO_STATUS 寄存器数值
 */
u8 YN2410_check_FIFO_STATUS(void)
{
	u8 flag = 0;

	flag = YN2410_Read_reg(R_REGISTER + FIFO_STATUS);
	return flag;
}

/**
 * 功能：设置射频工作频点信道号（2400MHz + channel）
 * 参数：channel 射频信道号
 * 返回值：无
 */
void YN2410_Set_Channel(u8 channel)
{
	YN2410_Write_reg(W_REGISTER + RF_CH, channel);
}

/**
 * 功能：发送 FLUSH_TX 命令清空芯片 TX FIFO
 * 参数：无
 * 返回值：无
 */
void YN2410_Clear_TxFifo(void)
{
	YN2410_Write_reg(FLUSH_TX, 0x00);
}

/**
 * 功能：发送 FLUSH_RX 命令清空芯片 RX FIFO
 * 参数：无
 * 返回值：无
 */
void YN2410_Clear_RxFifo(void)
{
	YN2410_Write_reg(FLUSH_RX, 0x00);
}

/**
 * 功能：从芯片 RX FIFO 读取指定长度的有效载荷数据
 * 参数：databuff 接收数据缓冲区指针；datalen 读取字节长度
 * 返回值：无
 */
void YN2410_Read_RxData(u8 *databuff, u8 datalen)
{
	YN2410_Read_buff(R_RX_PAYLOAD, databuff, datalen);
}

/**
 * 功能：按帧头字节搜索并读取 RX FIFO 数据（旧辅助接口）
 * 参数：databuff 接收数据缓冲区指针；datalen 读取字节长度；data_header 期望匹配的帧头字节
 * 返回值：无
 */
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

/**
 * 功能：通过 W_TX_PAYLOAD 命令向 TX FIFO 写入待发送有效载荷（需要 ACK）
 * 参数：databuff 待发送数据缓冲区指针；datalen 写入字节长度
 * 返回值：无
 */
void YN2410_Write_TxData(u8 *databuff, u8 datalen)
{
	YN2410_Write_buff(W_TX_PAYLOAD, databuff, datalen);
}

/**
 * 功能：通过 W_TX_PAYLOAD_NOACK 命令向 TX FIFO 写入无应答发送载荷
 * 参数：databuff 待发送数据缓冲区指针；datalen 写入字节长度
 * 返回值：无
 */
void YN2410_Write_TxData_NoAck(u8 *databuff, u8 datalen)
{
	YN2410_Write_buff(W_TX_PAYLOAD_NOACK, databuff, datalen);
}

/**
 * 功能：SPI 通信自检，向 RX_ADDR_P0 (0x0A) 写入 AA BB CC DD EE 并回读比对，不一致则延时 450ms 重试
 * 参数：无
 * 返回值：无
 */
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

/**
 * 功能：通用芯片初始化入口（默认调用 ESB 发送核心初始化）
 * 参数：无
 * 返回值：无
 */
void YN2410_init(void)
{
	YN2410_TxCoreInit();
}

/**
 * 功能：校验旧格式 12 字节帧（帧头 0x42 + 末字节异或校验）并打印相邻收包时间间隔
 * 参数：data_buff 待校验数据缓冲区指针；datalen 数据长度
 * 返回值：无
 */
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

	/* 计算前 11 字节异或校验值 */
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

#if dedug_mode
		for (i = 0; i < 12; i++)
		{
			printf("0x%X ", data_buff[i]);
		}
#endif

		if (is_first_packet)
		{
			printf("    间隔:首包");
		}
		else
		{
			printf("    %lu us", interval_time_us);
		}
		printf("\n\n\n");
		success_flag = 0;
	}
}
