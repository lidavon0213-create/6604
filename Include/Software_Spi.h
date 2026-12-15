#ifndef __SOFTWARE_SPI_H__
#define __SOFTWARE_SPI_H__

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

#define SCN_PIN GPIO_PIN_1
#define SCN_PORT GPIOA

#define SCK_PIN GPIO_PIN_0
#define SCK_PORT GPIOB

#define DAT_PIN GPIO_PIN_0
#define DAT_PORT GPIOA

#define SCN_OUT_H()                          \
	do                                       \
	{                                        \
		std_gpio_set_pin(SCN_PORT, SCN_PIN); \
	} while (0)

#define SCN_OUT_L()                            \
	do                                         \
	{                                          \
		std_gpio_reset_pin(SCN_PORT, SCN_PIN); \
	} while (0)

#define SCK_OUT_H()                          \
	do                                       \
	{                                        \
		std_gpio_set_pin(SCK_PORT, SCK_PIN); \
	} while (0)

#define SCK_OUT_L()                            \
	do                                         \
	{                                          \
		std_gpio_reset_pin(SCK_PORT, SCK_PIN); \
	} while (0)

#define DATA_OUT_H()                         \
	do                                       \
	{                                        \
		std_gpio_set_pin(DAT_PORT, DAT_PIN); \
	} while (0)

#define DATA_OUT_L()                           \
	do                                         \
	{                                          \
		std_gpio_reset_pin(DAT_PORT, DAT_PIN); \
	} while (0)

void Sotfware_Spi_SetMosi(void);
void Sotfware_Spi_SetMiso(void);
void Sotfware_Spi_write_byte(u8 data);
u8 Sotfware_Spi_read_byte(void);

#endif
