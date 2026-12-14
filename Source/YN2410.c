#include "YN2410.h"
#include "Software_Spi.h"

void YN2410_Write_reg(u8 address, u8 value)
{
	Sotfware_Spi_SetMosi();
	SCN_OUT_H();
	SCN_OUT_L();

	Sotfware_Spi_write_byte(address);
	Sotfware_Spi_write_byte(value);

	SCN_OUT_H();
}

u8 YN2410_Read_reg(u8 address)
{
	u8 value = 0;

	Sotfware_Spi_SetMosi();
	SCN_OUT_H();
	SCN_OUT_L();

	Sotfware_Spi_write_byte(address);

	value = Sotfware_Spi_read_byte();

	SCN_OUT_H();

	return value;
}

void YN2410_Write_buff(u8 address, u8 *data_buff, u8 data_len)
{
	u8 i = 0;

	Sotfware_Spi_SetMosi();
	SCN_OUT_H();
	SCN_OUT_L();

	Sotfware_Spi_write_byte(address);
	for (i = 0; i < data_len; i++)
	{
		Sotfware_Spi_write_byte(data_buff[i]);
	}

	SCN_OUT_H();
}

void YN2410_Read_buff(u8 address, u8 *data_buff, u8 data_len)
{
	u8 i = 0;

	Sotfware_Spi_SetMosi();
	SCN_OUT_H();
	SCN_OUT_L();

	Sotfware_Spi_write_byte(address);

	Sotfware_Spi_SetMiso();
	for (i = 0; i < data_len; i++)
	{
		data_buff[i] = Sotfware_Spi_read_byte();
	}

	SCN_OUT_H();
}
