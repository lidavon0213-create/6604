#include "YN2410.h"
#include "Software_Spi.h"

/**
 * 功能：向 YN2410/BMR710 指定寄存器或命令字写入 1 字节数据
 * 参数：address SPI 命令字或寄存器写地址；value 写入的 1 字节数值
 * 返回值：无
 */
void YN2410_Write_reg(u8 address, u8 value)
{
	Sotfware_Spi_SetMosi();
	SCN_OUT_H();
	SCN_OUT_L();

	Sotfware_Spi_write_byte(address);
	Sotfware_Spi_write_byte(value);

	SCN_OUT_H();
}

/**
 * 功能：从 YN2410/BMR710 指定寄存器或命令字读取 1 字节数据
 * 参数：address SPI 命令字或寄存器读地址
 * 返回值：读取到的 1 字节寄存器值
 */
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

/**
 * 功能：向 YN2410/BMR710 指定寄存器或 FIFO 连续写入多字节数据
 * 参数：address SPI 命令字或寄存器写地址；data_buff 待写入数据缓冲区指针；data_len 写入字节长度
 * 返回值：无
 */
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

/**
 * 功能：从 YN2410/BMR710 指定寄存器或 FIFO 连续读取多字节数据
 * 参数：address SPI 命令字或寄存器读地址；data_buff 接收数据缓冲区指针；data_len 读取字节长度
 * 返回值：无
 */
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
