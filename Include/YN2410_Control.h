#ifndef __YN2410_CONTROL_H__
#define __YN2410_CONTROL_H__

#include "common.h"
#include "YN2410.h"
#include "uart_bsp.h"

/*************************other_name************************************/
#define u8 unsigned char
#define u16 unsigned int
#define u32 unsigned long int
#define uint8_t unsigned char
#define uint16_t unsigned int
#define uint32_t unsigned long int

#define DEF_SET_BIT0 0x01
#define DEF_SET_BIT1 0x02
#define DEF_SET_BIT2 0x04
#define DEF_SET_BIT3 0x08
#define DEF_SET_BIT4 0x10
#define DEF_SET_BIT5 0x20
#define DEF_SET_BIT6 0x40
#define DEF_SET_BIT7 0x80

#define DEF_CLR_BIT0 0xFE
#define DEF_CLR_BIT1 0xFD
#define DEF_CLR_BIT2 0xFB
#define DEF_CLR_BIT3 0xF7
#define DEF_CLR_BIT4 0xEF
#define DEF_CLR_BIT5 0xDF
#define DEF_CLR_BIT6 0xBF
#define DEF_CLR_BIT7 0x7F
/*********************************************************************/

/************************* 1710 commands ************************************/
#define R_REGISTER 0x00
#define W_REGISTER 0x20
#define R_RX_PAYLOAD 0x61
#define W_TX_PAYLOAD 0xA0
#define FLUSH_TX 0xE1
#define FLUSH_RX 0xE2
#define REUSE_TX_PL 0xE3
#define ACTIVATE 0x50
#define R_RX_PL_WID 0x60
#define W_ACK_PAYLOAD 0xA8
#define W_TX_PAYLOAD_NOACK 0xB0
#define CE_FSPI_ON 0xFD
#define CE_FSPI_OFF 0xFC
#define RST_FSPI_HOLD 0x53
#define WR_REGISTER_ALG 0x00
#define SPI_4W 0x99
#define NOP_B 0xFF
/*******************************************************************************/

/************************* 1710 registers(addresses) ************************************/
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
/*****************************************************************************************/
#define send_cnt 10
#define iqr_cnt 100
#define YN2410_TX_IRQ_TIMEOUT_100US 250u    /* ESB 最大重传 16*(1ms+0.19ms)≈19ms，留 25ms 超时余量 */
#define YN2410_RX_IRQ_TIMEOUT_100US 30u     /* 与参考 RX 一致：30*100us=3ms 接收窗口 */
#define YN2410_TX_IRQ_RESET_THRESHOLD 20u   /* TX 连续超时 > 20 次重新初始化（永久生效） */
#define YN2410_RX_IRQ_RESET_THRESHOLD 300u  /* RX 连续超时 > 300 次（约 1000ms）重新初始化（首次收包后取消） */
#define YN2410_RX_STARTUP_TIMEOUT_US 200000UL
#define error_max_cnt 50

#define DR_2M 0 // 仅在配置为 Rate_2M下置1

#define Rate_1M 0x10
#define Rate_250K 0x90
#define Rate_500K 0xD0

#if DR_2M
#define Rate_2M 0x50
#endif

#define lead_code_len 1

/* ESB 模式参数：与参考 TX/RX 工程保持一致 */
#define Rx_data_len 14
#define YN2410_RF_CHANNEL 10
#define YN2410_ADDR_LEN 5

/* FEATURE (0x1D) 寄存器位定义（详见 BMR710 规格书第 49 页） */
#define YN2410_FEATURE_MUX_PA_IRQ 0x40 /* bit6: 0=IRQ 引脚输出中断信号, 1=输出 EN_PA 信号 */
#define YN2410_FEATURE_CE_SEL 0x20     /* bit5: 0=CE 引脚控制, 1=SPI 命令控制 CE (CE_FSPI_ON/OFF) */
#define YN2410_FEATURE_FIFO_32 0x00    /* bit4:3=00: 数据 FIFO 长度选择 32 byte */
#define YN2410_FEATURE_FIFO_64 0x08    /* bit4:3=01: 数据 FIFO 长度选择 64 byte */
#define YN2410_FEATURE_FIFO_128 0x10   /* bit4:3=10: 数据 FIFO 长度选择 128 byte */
#define YN2410_FEATURE_FIFO_256 0x18   /* bit4:3=11: 数据 FIFO 长度选择 256 byte */
#define YN2410_FEATURE_EN_DPL 0x04     /* bit2: 1=使能动态 PAYLOAD 长度 */
#define YN2410_FEATURE_EN_ACK_PAY 0x02 /* bit1: 1=使能 ACK 带 PAYLOAD */
#define YN2410_FEATURE_EN_NOACK 0x01   /* bit0: 1=使能 W_TX_PAYLOAD_NOACK 命令 */

/*
 * RX FIFO diagnostic experiments.
 * Enable exactly one experiment at a time. Set both to 0 for normal code.
 * Experiment 1: wait for RX_FULL, then read one payload at a time.
 * Experiment 2: wait for RX_FULL, drain all valid payloads, then inspect
 *               repeated invalid reads while RX_EMPTY remains isolated.
 */
#define RX_FIFO_TEST_1 0
#define RX_FIFO_TEST_2 0
#define TX_DIAGNOSTIC_TEST 0

#if (RX_FIFO_TEST_1 && RX_FIFO_TEST_2)
#error "Enable only one RX FIFO experiment"
#endif

#if (TX_DIAGNOSTIC_TEST && (RX_FIFO_TEST_1 || RX_FIFO_TEST_2))
#error "TX diagnostic and RX FIFO experiments are mutually exclusive"
#endif

#define RX_FIFO_TEST_MAX_PACKETS 8
#define RX_FIFO_TEST_FORCED_READS 16
#define TX_DIAGNOSTIC_PACKET_COUNT 8
#define RX_FIFO_EMPTY_MASK 0x01
#define RX_FIFO_FULL_MASK 0x02
#define RX_DR_MASK 0x40
#define RX_P_NO_MASK 0x0E /* STATUS[3:1]：可读 payload 的 pipe 号 */
#define RX_P_NO_P0 0x00   /* 000：pipe0 有包 */
#define RX_IRQ_RPD_MASK 0x01
#define TX_FIFO_EMPTY_MASK 0x10
#define MAX_RT_MASK 0x10
#define TX_DS_MASK 0x20

#define exchange_address_1 0x11
#define exchange_address_2 0x22
#define exchange_address_3 0x33
#define exchange_address_4 0x44
#define exchange_address_5 0x55

#define IRQ_PIN GPIO_PIN_5
#define IRQ_PORT GPIOA

/* 逻辑分析仪测试点：每发完一个包翻转一次 */
#define TEST_PIN_PORT GPIOC
#define TEST_PIN GPIO_PIN_1

#define read_IRQ() {std_gpio_get_input_pin(IRQ_PORT, IRQ_PIN)}

#define EN_PIN GPIO_PIN_4
#define EN_PORT GPIOA

#define Ce_On()                            \
    {                                      \
        std_gpio_set_pin(EN_PORT, EN_PIN); \
    }
#define Ce_Off()                             \
    {                                        \
        std_gpio_reset_pin(EN_PORT, EN_PIN); \
    }

#define CE_debug 1

#define dedug_mode 0

extern unsigned char Rf_data_buff[20];
extern unsigned char Rf_ack_rx_buff[20];
extern unsigned char Rf_ack_tx_buff[20];
extern unsigned int error_cnt;
extern u8 Tx_Irq_Cnt;               /* TX 连续未触发 IRQ 超时计数 */
extern u16 Rx_Irq_Cnt;              /* RX 连续未收到包超时计数（约 3.3ms/次，300 次约 1000ms） */
extern u8 rx_valid_packet_received; /* 收到过正确包后置 1，永久关闭 RX 连续超时复位机制 */
extern u8 yn2410_last_status;       /* 最近一次中断读取到的 STATUS 寄存器值 */
extern u8 yn2410_last_fifo_status;  /* 最近一次中断读取到的 FIFO_STATUS 寄存器值 */

void YN2410_power_on_success(void);
void YN2410_SpiSelfCheck(void);
void YN2410_init(void);
void YN2410_TxInit(void);
void YN2410_RxInit(void);
void YN2410_RxStartupCheck(void);

void YN2410_CeOn_By_Order(void);
void YN2410_CeOff_By_Order(void);

u8 Rf_Server_Tx_Ack(u8 *tx_buff, u8 *ack_rx_buff, u8 data_len);
u8 Rf_Server_Rx_Ack(u8 *rx_buff, u8 *ack_tx_buff, u8 data_len);

void Rf_Server_Tx_IRQ(void);

void Rf_Server_Rx_wait(void);
u8 Rf_Server_Rx_ON_DieWait_1(void);

u8 YN2410_check_FIFO_STATUS(void);
u8 YN2410_Get_Order_success(void);
u8 YN2410_Check_Data_ReceiveSuccess(void);
u8 YN2410_Get_RxFifo_Number(void);
u8 YN2410_Read_FIFO_STATUS(void);
void YN2410_Set_Data_len(u8 len);
void YN2410_Tx_Ack_set(void);
void YN2410_Write_AckPayload(u8 *databuff, u8 datalen);
void YN2410_Set_Rate(u8 Rate);
void YN2410_Set_address(u8 address_len);
void YN2410_Set_Channel(u8 channel);

void YN2410_ClearIrq(void);

u8 YN2410_Check_Order_Flag(void);

void YN2410_Set_TxMode(void);
void YN2410_Set_RxMode(void);
void YN2410_Set_SleepMode(void);

void YN2410_Clear_TxFifo(void);
void YN2410_Clear_RxFifo(void);

void YN2410_Read_RxData_buff(u8 *databuff, u8 datalen, u8 data_header);
void YN2410_Read_RxData(u8 *databuff, u8 datalen);
void YN2410_Write_TxData(u8 *databuff, u8 datalen);
void YN2410_Write_TxData_NoAck(u8 *databuff, u8 datalen);

void YN2410_GpioInit(void);

void printf_Rx_Successful_Tx(u8 *data_buff, u8 datalen);

#endif
