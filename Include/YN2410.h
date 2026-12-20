/************************************************************************************************/
/**
 * 文件：YN2410.h
 * 说明：YN2410 / BMR710 芯片 SPI 寄存器读写协议层头文件。
 *
 * 移植说明：
 *   本层完全基于 Software_Spi 提供的 4 个底层函数实现，与具体 MCU 无关，移植时无需修改。
 */
/************************************************************************************************/

#ifndef __YN2410_H__
#define __YN2410_H__

#include "common.h"
#include "uart_bsp.h"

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

/* 单字节与多字节 SPI 寄存器/FIFO 访问接口 */
void YN2410_Write_reg(u8 address, u8 value);
u8 YN2410_Read_reg(u8 address);
void YN2410_Write_buff(u8 address, u8 *data_buff, u8 data_len);
void YN2410_Read_buff(u8 address, u8 *data_buff, u8 data_len);

#endif
