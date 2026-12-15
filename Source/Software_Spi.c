#include "Software_Spi.h"

/* PA0 方向：0 = 未配置，1 = 输出（MOSI），2 = 输入（MISO） */
static u8 s_spi_dir = 0;

/**
 * 功能：初始化三线软件 SPI 所使用的 GPIO 引脚（PA1=CSN、PB0=SCK、PA0=DAT）
 * 参数：无
 * 返回值：无
 */
static void Sotfware_Spi_GpioInit(void)
{
	std_gpio_init_t gpio_config = {0};

	/* 使能 GPIOA 与 GPIOB 外设时钟 */
	std_rcc_gpio_clk_enable(RCC_PERIPH_CLK_GPIOA | RCC_PERIPH_CLK_GPIOB);

	/* 软件 SPI 引脚映射：PA1 -> SPI_SCN，PB0 -> SPI_SCK，PA0 -> SPI_DAT */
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

/**
 * 功能：将三线软件 SPI 的数据引脚 PA0 切换为输出（MOSI）方向
 * 参数：无
 * 返回值：无
 */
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

	/* 三线 SPI 仅切换 PA0 方向，保持片选与时钟配置不变 */
	std_gpio_set_pin_mode(DAT_PORT, DAT_PIN, GPIO_MODE_OUTPUT);
	s_spi_dir = 1;
}

/**
 * 功能：将三线软件 SPI 的数据引脚 PA0 切换为输入（MISO）方向
 * 参数：无
 * 返回值：无
 */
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

/* 展开 8 位串行写操作，调用 SDK 内联 GPIO 接口并保留时钟高电平建立时间 */
#define SOFT_SPI_WRITE_BIT(mask)                  \
	do                                            \
	{                                             \
		std_gpio_reset_pin(SCK_PORT, SCK_PIN);    \
		if (data & (mask))                        \
		{                                         \
			std_gpio_set_pin(DAT_PORT, DAT_PIN);  \
		}                                         \
		else                                      \
		{                                         \
			std_gpio_reset_pin(DAT_PORT, DAT_PIN);\
		}                                         \
		std_gpio_set_pin(SCK_PORT, SCK_PIN);      \
		__NOP();                                  \
		__NOP();                                  \
	} while (0)

/**
 * 功能：通过三线软件 SPI 高位优先（MSB）写入 1 字节数据
 * 参数：data 待发送的 1 字节数据
 * 返回值：无
 */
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

/* 48MHz 下三个空指令提供至少 62.5ns，调用 SDK 内联接口采样 MISO 电平 */
#define SOFT_SPI_READ_BIT()                                                             \
	do                                                                                  \
	{                                                                                   \
		std_gpio_set_pin(SCK_PORT, SCK_PIN);                                            \
		__NOP();                                                                        \
		__NOP();                                                                        \
		__NOP();                                                                        \
		value = (value << 1) | (std_gpio_get_input_pin(DAT_PORT, DAT_PIN) ? 1U : 0U);   \
		std_gpio_reset_pin(SCK_PORT, SCK_PIN);                                          \
		__NOP();                                                                        \
		__NOP();                                                                        \
	} while (0)

/**
 * 功能：通过三线软件 SPI 高位优先（MSB）读取 1 字节数据
 * 参数：无
 * 返回值：读取到的 1 字节数据
 */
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
