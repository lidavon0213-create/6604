#include "Software_Spi.h"

/* PA0 方向：0 = 未配置，1 = 输出(MOSI)，2 = 输入(MISO) */
static u8 s_spi_dir = 0;

/* 完整 GPIO 配置只执行一次，避免每条 SPI 命令重复清零配置结构体。 */
static void Sotfware_Spi_GpioInit(void)
{
	std_gpio_init_t gpio_config = {0};
    
    /* GPIO外设时钟使能 */  
    std_rcc_gpio_clk_enable(RCC_PERIPH_CLK_GPIOA | RCC_PERIPH_CLK_GPIOB);

    /* SPI1 GPIO 配置 
		PA1		------> SPI_SCN
		PB0     ------> SPI_SCK
       	PA0     ------> SPI_DAT
    */
    gpio_config.pin = GPIO_PIN_0;
    gpio_config.mode = GPIO_MODE_OUTPUT;
    gpio_config.pull = GPIO_NOPULL;
    gpio_config.output_type = GPIO_OUTPUT_PUSHPULL;
    std_gpio_init(GPIOB, &gpio_config);
    
    gpio_config.pin = GPIO_PIN_0 | GPIO_PIN_1;
    std_gpio_init(GPIOA, &gpio_config);

	SCK_OUT_L();
	DATA_OUT_L();
	SCN_OUT_H();
	s_spi_dir = 1;
}

void Sotfware_Spi_SetMosi(void)
{
	if (s_spi_dir == 1)
	{
		return;
	}

	if (s_spi_dir == 0)
	{
		Sotfware_Spi_GpioInit();
		return;
	}

	/* 三线 SPI 只切换 PA0 方向，保持片选、时钟和其他 GPIO 的配置。 */
	std_gpio_set_pin_mode(DAT_PORT, DAT_PIN, GPIO_MODE_OUTPUT);
	s_spi_dir = 1;
}

void Sotfware_Spi_SetMiso(void)
{
	if (s_spi_dir == 2)
	{
		return;
	}

	if (s_spi_dir == 0)
	{
		Sotfware_Spi_GpioInit();
	}

	std_gpio_set_pin_mode(DAT_PORT, DAT_PIN, GPIO_MODE_INPUT);
	s_spi_dir = 2;
}

/* 展开八个位，省去逐位循环和移位；保留高电平时间，避免连续写时钟过快。 */
#define SOFT_SPI_WRITE_BIT(mask)                 \
	do                                         \
	{                                          \
		SCK_PORT->BR = SCK_PIN;                 \
		if (data & (mask))                      \
		{                                      \
			DAT_PORT->BSR = DAT_PIN;            \
		}                                      \
		else                                   \
		{                                      \
			DAT_PORT->BR = DAT_PIN;             \
		}                                      \
		SCK_PORT->BSR = SCK_PIN;                \
		__NOP();                               \
		__NOP();                               \
	} while (0)

void Sotfware_Spi_write_byte(u8 data)
{
	SOFT_SPI_WRITE_BIT(0x80);
	SOFT_SPI_WRITE_BIT(0x40);
	SOFT_SPI_WRITE_BIT(0x20);
	SOFT_SPI_WRITE_BIT(0x10);
	SOFT_SPI_WRITE_BIT(0x08);
	SOFT_SPI_WRITE_BIT(0x04);
	SOFT_SPI_WRITE_BIT(0x02);
	SOFT_SPI_WRITE_BIT(0x01);
	SCK_OUT_L();
	DATA_OUT_L();
}

/* 48MHz 下三个空指令提供至少 62.5ns，给读数据输出和采样留出时间。 */
#define SOFT_SPI_READ_BIT()                                               \
	do                                                                   \
	{                                                                    \
		SCK_PORT->BSR = SCK_PIN;                                          \
		__NOP();                                                         \
		__NOP();                                                         \
		__NOP();                                                         \
		value = (value << 1) | ((DAT_PORT->IDR & DAT_PIN) ? 1U : 0U);      \
		SCK_PORT->BR = SCK_PIN;                                           \
		__NOP();                                                         \
		__NOP();                                                         \
	} while (0)

u8 Sotfware_Spi_read_byte(void)
{
	u32 value = 0;
	Sotfware_Spi_SetMiso();
	SCK_OUT_L();

	SOFT_SPI_READ_BIT();
	SOFT_SPI_READ_BIT();
	SOFT_SPI_READ_BIT();
	SOFT_SPI_READ_BIT();
	SOFT_SPI_READ_BIT();
	SOFT_SPI_READ_BIT();
	SOFT_SPI_READ_BIT();
	SOFT_SPI_READ_BIT();
	return (u8)value;
}
