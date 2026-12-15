#include "Play_Game.h"

#define CE_PIN GPIO_PIN_5
#define SCK_PIN GPIO_PIN_3
#define DATA_PIN GPIO_PIN_4

/**
 * 功能：按同步时序死等发送 1 字节数据到数据引脚
 * 参数：send_data 待发送的 1 字节数据
 * 返回值：无
 */
void PlayGame_Write_Byte_By_DieWait(u8 send_data)
{
	u8 i = 0;

	PlayGame_Wait_CeOn();

	for (i = 0; i < 8; i++)
	{
		if (send_data & 0x01)
		{
			std_gpio_reset_pin(GPIOB, DATA_PIN);
		}
		else
		{
			std_gpio_set_pin(GPIOB, DATA_PIN);
		}

		send_data >>= 1;
		while (std_gpio_get_input_pin(GPIOB, SCK_PIN) == true)
		{
		}

		if (send_data == 0)
		{
			std_gpio_set_pin(GPIOB, DATA_PIN);
			break;
		}
	}
}

/**
 * 功能：初始化 PlayGame 外设接口对应的 GPIOB 引脚（CE、SCK、DATA）
 * 参数：无
 * 返回值：无
 */
void PlayGame_Gpio_init(void)
{
	std_gpio_init_t gpio_config = {0};

	std_rcc_gpio_clk_enable(RCC_PERIPH_CLK_GPIOB);

	/* PB5 -> CE，下拉输入 */
	gpio_config.pin = CE_PIN;
	gpio_config.mode = GPIO_MODE_INPUT;
	gpio_config.pull = GPIO_PULLDOWN;
	gpio_config.output_type = GPIO_OUTPUT_OPENDRAIN;
	std_gpio_init(GPIOB, &gpio_config);

	/* PB3 -> SCK，上拉输入 */
	gpio_config.pin = SCK_PIN;
	gpio_config.mode = GPIO_MODE_INPUT;
	gpio_config.pull = GPIO_PULLUP;
	gpio_config.output_type = GPIO_OUTPUT_OPENDRAIN;
	std_gpio_init(GPIOB, &gpio_config);

	/* PB4 -> DATA，推挽输出 */
	gpio_config.pin = DATA_PIN;
	gpio_config.mode = GPIO_MODE_OUTPUT;
	gpio_config.pull = GPIO_PULLUP;
	gpio_config.output_type = GPIO_OUTPUT_PUSHPULL;
	std_gpio_init(GPIOB, &gpio_config);
}

/**
 * 功能：阻塞等待 CE 引脚电平拉高
 * 参数：无
 * 返回值：无
 */
void PlayGame_Wait_CeOn(void)
{
	while (std_gpio_get_input_pin(GPIOB, CE_PIN) == false)
	{
	}
}
