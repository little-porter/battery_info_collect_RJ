#ifndef __MODBUS_H__
#define __MODBUS_H__

#include <stdint.h>
#include <string.h>

uint16_t modbus_calculate_crc_ota(uint16_t cal_crc,uint8_t *data,uint32_t length);
void modbus_generate_crcTable(void);
uint16_t modbus_calculate_crc(uint8_t *data,uint16_t length);
void modbus_msg_deal_handler(uint8_t *data,uint16_t length);

void uart_data_send(uint8_t *data,uint16_t len);

void modbus_reg_write(uint16_t addr,uint16_t *data,uint16_t num);
void modbus_reg_read(uint16_t addr,uint16_t *data,uint16_t num);
void modbus_reg_write_no_reverse(uint16_t addr,uint16_t *data,uint16_t num);
void modbus_reg_read_no_reverse(uint16_t addr,uint16_t *data,uint16_t num);


#define CONFIG_REG_ADDR			0x0000
#define DATA_REG_ADDR			0x1000

#define VOLTAGE_REG_ADDR		0x1003
#define INRES_REG_ADDR			0x1004
#define CFDLC_REG_ADDR			0x1001
#define CFDZT_REG_ADDR			0x1002
#define BAT_TEMP_REG_ADDR		0x1005
#define CO_REG_ADDR				0x1006
#define H2_REG_ADDR				0x1007
#define SMOKE_REG_ADDR			0x1008
#define	ENV_TEMP_REG_ADDR		0x1009
#define	HUMIDITY_REG_ADDR		0x100A

#define CAlIBRATE_REG_ADDR		0x4001

#endif
