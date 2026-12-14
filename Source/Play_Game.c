#include "Play_Game.h"

#define CE_PIN 		GPIO_PIN_5
#define SCK_PIN		GPIO_PIN_3
#define DATA_PIN	GPIO_PIN_4

void PlayGame_Write_Byte_By_DieWait(u8 send_data)
{
	u8 i = 0;
	PlayGame_Wait_CeOn();

	for(i = 0; i < 8; i++)
	{
		if(send_data & 0x01)
		{
			std_gpio_reset_pin(GPIOB,GPIO_PIN_4);
		}
		else
		{
			std_gpio_set_pin(GPIOB,GPIO_PIN_4);
		}
		
		send_data >>= 1;
		while(std_gpio_get_input_pin(GPIOB,SCK_PIN) == true); 
				
		if(send_data == 0)
		{
			std_gpio_set_pin(GPIOB,GPIO_PIN_4);
			break;
		}

	}
	
}

void PlayGame_Gpio_init(void)
{
	std_gpio_init_t gpio_config = {0} ;
	
	std_rcc_gpio_clk_enable(RCC_PERIPH_CLK_GPIOB);

	/*
		B5--->CE
		PULL_DOWM_IN
	*/
    gpio_config.pin = GPIO_PIN_5;
    gpio_config.mode = GPIO_MODE_INPUT;
    gpio_config.pull = GPIO_PULLDOWN;
    gpio_config.output_type = GPIO_OUTPUT_OPENDRAIN;
    std_gpio_init(GPIOB,&gpio_config);

	/*
		B3--->SCK
		PULL_UP_IN
	*/
	gpio_config.pin = GPIO_PIN_3;
    gpio_config.mode = GPIO_MODE_INPUT;
    gpio_config.pull = GPIO_PULLUP;
    gpio_config.output_type = GPIO_OUTPUT_OPENDRAIN;
    std_gpio_init(GPIOB,&gpio_config);

	/*
		B4--->DATA
		OUTPUT_PUSHPULL
	*/
	gpio_config.pin = GPIO_PIN_4;
    gpio_config.mode = GPIO_MODE_OUTPUT;
    gpio_config.pull = GPIO_PULLUP;
    gpio_config.output_type = GPIO_OUTPUT_PUSHPULL;
    std_gpio_init(GPIOB,&gpio_config);
}

void PlayGame_Wait_CeOn(void)
{
	while((std_gpio_get_input_pin(GPIOB,CE_PIN)) == false);
}
