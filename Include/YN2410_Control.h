/************************************************************************************************/
/**
 * 文件：YN2410_Control.h
 * 说明：YN2410 / BMR710 2.4GHz 射频芯片 ESB（自动应答 + ACK 带载荷）控制层 SDK 头文件。
 *
 * 移植说明（更换主控 MCU 时仅需关注以下 3 处）：
 *   1. 下方“平台引脚配置区”的 IRQ / CE / 测试点 GPIO 宏定义，以及 YN2410_GpioInit() 实现；
 *   2. 平台需提供微秒/毫秒延时函数 std_delayus()、std_delayms() 与微秒时基 get_system_time_us()；
 *   3. 下方“射频参数配置区”的参数（地址、信道、速率、载荷长度、前导码）须保证收发两端一致。
 */
/************************************************************************************************/

#ifndef __YN2410_CONTROL_H__
#define __YN2410_CONTROL_H__

#include "common.h"
#include "YN2410.h"
#include "uart_bsp.h"

/*==============================================================================================*/
/*                                   1. 平台引脚配置区（移植修改）                               */
/*==============================================================================================*/

#define IRQ_PIN GPIO_PIN_5 /* 芯片中断输出引脚（低电平有效，MCU 需配置上拉输入） */
#define IRQ_PORT GPIOA

#define EN_PIN GPIO_PIN_4 /* 芯片物理 CE 引脚（当前使用 SPI 命令 CE，引脚默认输出低） */
#define EN_PORT GPIOA

#define TEST_PIN_PORT GPIOC /* 可选调试测试点引脚（逻辑分析仪观察发包节奏，不用可留空实现） */
#define TEST_PIN GPIO_PIN_1

#define read_IRQ() (std_gpio_get_input_pin(IRQ_PORT, IRQ_PIN))

#define Ce_On()                            \
	do                                     \
	{                                      \
		std_gpio_set_pin(EN_PORT, EN_PIN); \
	} while (0)

#define Ce_Off()                             \
	do                                       \
	{                                        \
		std_gpio_reset_pin(EN_PORT, EN_PIN); \
	} while (0)

/*==============================================================================================*/
/*                            2. 射频通信参数配置区（收发两端须保持一致）                         */
/*==============================================================================================*/

#define YN2410_PAYLOAD_BUF_SIZE 64 /* 收发与 ACK 载荷缓冲区最大容量（字节） */
#define Rx_data_len 14             /* 当前 ESB 固定有效载荷长度（字节，最大支持 64；>32 自动启用 7 位长度域） */

#if (Rx_data_len == 0) || (Rx_data_len > YN2410_PAYLOAD_BUF_SIZE)
#error "Rx_data_len 必须在 1 ~ YN2410_PAYLOAD_BUF_SIZE(64) 字节范围内"
#endif

#define YN2410_RF_CHANNEL 10 /* 工作频点信道号：实际频率 = 2400 + YN2410_RF_CHANNEL (MHz) */
#define YN2410_ADDR_LEN 5    /* 通信地址宽度（支持 3 / 4 / 5 字节） */
#define lead_code_len 1      /* 前导码字节数（1 ~ 7 字节） */

/* 5 字节通信地址（TX_ADDR 与 RX_ADDR_P0 共用，收发两端须一致） */
#define exchange_address_1 0x11
#define exchange_address_2 0x22
#define exchange_address_3 0x33
#define exchange_address_4 0x44
#define exchange_address_5 0x55

/* 空中速率与发射功率配置字（RF_SETUP 寄存器，低 6 位 0x10 对应 0dBm） */
#define DR_2M 0 /* 仅在配置为 2Mbps 速率时置 1 */
#define Rate_1M 0x10
#define Rate_250K 0x90
#define Rate_500K 0xD0
#if DR_2M
#define Rate_2M 0x50
#endif

/*==============================================================================================*/
/*                                   3. 超时与自恢复保护参数区                                   */
/*==============================================================================================*/

#define YN2410_TX_IRQ_TIMEOUT_100US 1000u   /* TX 等待 IRQ 超时上限（单位 100us，1000 对应 100ms，兼容 250kbps+64B 满重传） */
#define YN2410_TX_IRQ_RESET_THRESHOLD 20u   /* TX 连续未触发 IRQ 超过该次数后自动重新初始化（永久生效） */
#define YN2410_TX_CHECK_PERIOD_US 3000000UL /* TX 自恢复固定检查周期：3 秒（校验 CONFIG 确保 SPI 与芯片正常） */
#define YN2410_TX_CONFIG_EXPECTED 0x4E      /* TX 正常工作状态下 CONFIG 寄存器期望值 */
#define YN2410_RX_CHECK_PERIOD_US 3000000UL /* RX 自恢复固定检查周期：3 秒（中途收到数据不重新计时） */
#define YN2410_RX_CONFIG_EXPECTED 0xBF      /* RX 正常待机（STB3）状态下 CONFIG 寄存器期望值 */

/*==============================================================================================*/
/*                                 4. 芯片 SPI 命令字与寄存器定义                                */
/*==============================================================================================*/

/* SPI 命令字 */
#define R_REGISTER 0x00         /* 读寄存器（与 5 位寄存器地址相加） */
#define W_REGISTER 0x20         /* 写寄存器（与 5 位寄存器地址相加） */
#define R_RX_PAYLOAD 0x61       /* 读取 RX FIFO 顶部载荷 */
#define W_TX_PAYLOAD 0xA0       /* 写入 TX FIFO 载荷（需自动应答） */
#define FLUSH_TX 0xE1           /* 清空 TX FIFO */
#define FLUSH_RX 0xE2           /* 清空 RX FIFO */
#define REUSE_TX_PL 0xE3        /* PTX 复用上一包 TX 载荷 */
#define ACTIVATE 0x50           /* 激活/禁用扩展命令（0x73 激活，0x8C 禁用） */
#define R_RX_PL_WID 0x60        /* 读取 RX FIFO 顶部有效载荷长度 */
#define W_ACK_PAYLOAD 0xA8      /* PRX 写入通道 0 的 ACK 载荷 */
#define W_TX_PAYLOAD_NOACK 0xB0 /* 写入无应答 TX 载荷 */
#define CE_FSPI_ON 0xFD         /* SPI 命令开启 CE */
#define CE_FSPI_OFF 0xFC        /* SPI 命令关闭 CE */
#define RST_FSPI_HOLD 0x53      /* SPI 软复位命令（0x5A 保持复位，0xA5 释放复位） */
#define WR_REGISTER_ALG 0x95    /* 芯片内部微调寄存器访问命令 */
#define SPI_4W 0x99             /* 切换 4 线 SPI 命令 */
#define NOP_B 0xFF              /* 空操作 */

/* 芯片寄存器地址 */
#define CONFIG 0x00
#define EN_AA 0x01
#define EN_RXADDR 0x02
#define SETUP_AW 0x03
#define SETUP_RETR 0x04
#define RF_CH 0x05
#define RF_SETUP 0x06
#define STATUS 0x07
#define OBSERVE_TX 0x08
#define IRQ_RPD 0x09
#define RX_ADDR_P0 0x0A
#define RX_ADDR_P1 0x0B
#define RX_ADDR_P2 0x0C
#define RX_ADDR_P3 0x0D
#define RX_ADDR_P4 0x0E
#define RX_ADDR_P5 0x0F
#define TX_ADDR 0x10
#define RX_PW_P0 0x11
#define RX_PW_P1 0x12
#define RX_PW_P2 0x13
#define RX_PW_P3 0x14
#define RX_PW_P4 0x15
#define RX_PW_P5 0x16
#define FIFO_STATUS 0x17
#define DEBUG 0x18
#define LLAYER 0x19
#define AFE 0x1A
#define MODEM 0x1B
#define DYNPD 0x1C
#define FEATURE 0x1D
#define BASEBAND 0x1E
#define MISC 0x1F

/* FEATURE (0x1D) 寄存器位定义（详见 BMR710 手册第 49 页） */
#define YN2410_FEATURE_MUX_PA_IRQ 0x40 /* bit6: 0=IRQ 引脚输出中断信号，1=输出 EN_PA 信号 */
#define YN2410_FEATURE_CE_SEL 0x20     /* bit5: 0=物理 CE 引脚控制，1=SPI 命令控制 CE */
#define YN2410_FEATURE_FIFO_32 0x00    /* bit4:3=00: 数据 FIFO 长度选择 32 字节 */
#define YN2410_FEATURE_FIFO_64 0x08    /* bit4:3=01: 数据 FIFO 长度选择 64 字节 */
#define YN2410_FEATURE_FIFO_128 0x10   /* bit4:3=10: 数据 FIFO 长度选择 128 字节 */
#define YN2410_FEATURE_FIFO_256 0x18   /* bit4:3=11: 数据 FIFO 长度选择 256 字节 */
#define YN2410_FEATURE_EN_DPL 0x04     /* bit2: 1=使能动态载荷长度 */
#define YN2410_FEATURE_EN_ACK_PAY 0x02 /* bit1: 1=使能 ACK 带载荷 */
#define YN2410_FEATURE_EN_NOACK 0x01   /* bit0: 1=使能 W_TX_PAYLOAD_NOACK 命令 */

/* STATUS / FIFO_STATUS 常用状态位掩码 */
#define RX_FIFO_EMPTY_MASK 0x01
#define RX_FIFO_FULL_MASK 0x02
#define TX_FIFO_EMPTY_MASK 0x10
#define MAX_RT_MASK 0x10
#define TX_DS_MASK 0x20
#define RX_DR_MASK 0x40
#define RX_P_NO_MASK 0x0E /* STATUS[3:1]：可读载荷对应的通道号 */
#define RX_P_NO_P0 0x00   /* 000：通道 0 有可读数据包 */

/*==============================================================================================*/
/*                                     5. 公开缓冲区与状态变量                                   */
/*==============================================================================================*/

extern unsigned char Rf_data_buff[YN2410_PAYLOAD_BUF_SIZE];   /* 主收发数据缓冲区 */
extern unsigned char Rf_ack_rx_buff[YN2410_PAYLOAD_BUF_SIZE]; /* TX 端收到的 ACK 载荷缓冲区 */
extern unsigned char Rf_ack_tx_buff[YN2410_PAYLOAD_BUF_SIZE]; /* RX 端待随 ACK 回发的载荷缓冲区 */

extern u8 Tx_Irq_Cnt;               /* TX 连续未触发 IRQ 超时计数 */
extern u8 rx_valid_packet_received; /* 本次 RX 初始化后是否已收到过有效数据（1=已收到，0=未收到） */
extern u8 yn2410_last_status;       /* 最近一次中断读取到的 STATUS 寄存器值 */
extern u8 yn2410_last_fifo_status;  /* 最近一次中断读取到的 FIFO_STATUS 寄存器值 */

/*==============================================================================================*/
/*                                      6. 公开 SDK 接口声明                                     */
/*==============================================================================================*/

/* 平台引脚初始化、SPI 自检与模式初始化 */
void YN2410_GpioInit(void);
void YN2410_SpiSelfCheck(void);
void YN2410_TxInit(void);
void YN2410_RxInit(void);
void YN2410_init(void);

/* ESB 核心收发与自恢复接口 */
u8 Rf_Server_Tx_Ack(u8 *tx_buff, u8 *ack_rx_buff, u8 data_len);
u8 Rf_Server_Rx_Ack(u8 *rx_buff, u8 *ack_tx_buff, u8 data_len);
void YN2410_TxSelfRecoveryCheck(void);
void YN2410_RxSelfRecoveryCheck(void);

/* 芯片工作模式、参数与 FIFO 底层辅助接口 */
void YN2410_CeOn_By_Order(void);
void YN2410_CeOff_By_Order(void);
void YN2410_Set_TxMode(void);
void YN2410_Set_RxMode(void);
void YN2410_Set_SleepMode(void);
void YN2410_Set_Rate(u8 Rate);
void YN2410_Set_Data_len(u8 len);
void YN2410_Set_address(u8 address_len);
void YN2410_Set_Channel(u8 channel);
void YN2410_ClearIrq(void);
void YN2410_Clear_TxFifo(void);
void YN2410_Clear_RxFifo(void);
u8 YN2410_Check_Data_ReceiveSuccess(void);
u8 YN2410_Get_RxFifo_Number(void);
u8 YN2410_Read_FIFO_STATUS(void);
void YN2410_Read_RxData(u8 *databuff, u8 datalen);
void YN2410_Write_TxData(u8 *databuff, u8 datalen);
void YN2410_Write_TxData_NoAck(u8 *databuff, u8 datalen);
void YN2410_Write_AckPayload(u8 *databuff, u8 datalen);
void YN2410_Tx_Ack_set(void);

#endif
