#include "GXHTC3.h"
#include "crc8.h"
#include "sysTask.h"
#include "modbus.h"
#include "flash.h"

#define GXHTC3_I2C_ADDR		0x70
#define GXHTC3_READ_ID_CMD	0xEFC8
#define GXHTC3_SLEEP_CMD	0xB098
#define GXHTC3_WAKEUP_CMD	0x3517

#define GXHTC3_TEMP_HUTY_NO_STRET_NORMAL_MEASURE_CMD	0x7866
#define GXHTC3_HUTY_TEMP_NO_STRET_NORMAL_MEASURE_CMD	0x58E0
#define GXHTC3_TEMP_HUTY_NO_STRET_LOW_MEASURE_CMD		0x609C
#define GXHTC3_HUTY_TEMP_NO_STRET_LOW_MEASURE_CMD		0x401A


#define GXHTC3_CONFIG_PARAM_ADDR  		GXHTC3_CONFIG_START_ADDR
#define GXHTC3_CONFIG_TEMP_K_H_REG		0x4021
#define GXHTC3_CONFIG_TEMP_K_L_REG		0x4022
#define GXHTC3_CONFIG_TEMP_B_H_REG		0x4023
#define GXHTC3_CONFIG_TEMP_B_L_REG		0x4024
#define GXHTC3_CONFIG_HUM_K_H_REG		0x4025
#define GXHTC3_CONFIG_HUM_K_L_REG		0x4026
#define GXHTC3_CONFIG_HUM_B_H_REG		0x4027
#define GXHTC3_CONFIG_HUM_B_L_REG		0x4028


typedef enum _GXHTC3_status
{
	GXHTC3_STATUS_WAKEUP = 0,
	GXHTC3_STATUS_READ_ID = 1,
	GXHTC3_STATUS_MEASURE = 2,
	GXHTC3_STATUS_READ_DATA = 3,
	GXHTC3_STATUS_SLEEP = 4,
}GXHTC3_status_t;



typedef struct
{
	uint8_t addr;
	uint16_t device_id;
	si2c_device_t i2c_dev;
	
	uint16_t temperature;
	uint16_t humidity;
	
	float temperature_value;
	float humidity_value;
	
	GXHTC3_status_t status;
}GXHTC3_device_t;

typedef enum _GXHTC3_process
{
	GXHTC3_PROCESS_INIT = 0,
	GXHTC3_PROCESS_SELFCHECK,
	GXHTC3_PROCESS_WORK,
}GXHTC3_process_t;

typedef struct _GXHTC3_config_param
{
	float temperature_k;
	float temperature_b;
	float humidity_k;
	float humidity_b;
	
}GXHTC3_config_param_t;



private GXHTC3_process_t GXHTC3_process = GXHTC3_PROCESS_INIT;
private GXHTC3_device_t GXHTC3_device;

/*校准系数*/
uint16_t GXHTC3_calibration_table[8] = {0};
private GXHTC3_config_param_t GXHTC3_config = {0};




void GXHTC3_config_param_save(void)
{
	/*保存参数*/
	uint8_t reply = 3;
	GXHTC3_config_param_t config_param = {0};
	uint16_t *data = (uint16_t *)&GXHTC3_config;
	uint16_t len = sizeof(GXHTC3_config_param_t);
	while((0 != memcmp(&config_param,&GXHTC3_config,sizeof(GXHTC3_config_param_t))) && (reply--)){
		flash_erase_one_page(GXHTC3_CONFIG_PARAM_ADDR);
		flash_write(GXHTC3_CONFIG_PARAM_ADDR,data,(len+1)/2);
		flash_read(GXHTC3_CONFIG_PARAM_ADDR,(uint8_t *)&config_param,sizeof(GXHTC3_config_param_t));
	}	
}

void GXHTC3_config_param_init(void)
{
	uint32_t t_k = 0,t_b = 0,h_k = 0, h_b = 0;
	flash_read(GXHTC3_CONFIG_PARAM_ADDR,(uint8_t *)&GXHTC3_config,sizeof(GXHTC3_config_param_t));
	memcpy(&t_k,&GXHTC3_config.temperature_k,sizeof(uint32_t));
	memcpy(&t_b,&GXHTC3_config.temperature_b,sizeof(uint32_t));
	memcpy(&h_k,&GXHTC3_config.humidity_k,sizeof(uint32_t));
	memcpy(&h_b,&GXHTC3_config.humidity_b,sizeof(uint32_t));
	
	
	
	if((t_k == 0xFFFFFFFF) || (t_b == 0xFFFFFFFF) || (h_b == 0xFFFFFFFF) || (h_b == 0xFFFFFFFF)){		//判断
		GXHTC3_config.temperature_k = 1.0f;
		GXHTC3_config.temperature_b = 0.0f;
		GXHTC3_config.humidity_k = 1.0f;
		GXHTC3_config.humidity_b = 0.0f;
		GXHTC3_config_param_save();
	}else{;}
	
	modbus_reg_write(GXHTC3_CONFIG_TEMP_K_H_REG,(uint16_t *)&GXHTC3_config.temperature_k,1);
	modbus_reg_write(GXHTC3_CONFIG_TEMP_K_L_REG,((uint16_t *)&GXHTC3_config.temperature_k)+1,1);
	modbus_reg_write(GXHTC3_CONFIG_TEMP_B_H_REG,(uint16_t *)&GXHTC3_config.temperature_b,1);
	modbus_reg_write(GXHTC3_CONFIG_TEMP_B_L_REG,((uint16_t *)&GXHTC3_config.temperature_b)+1,1);
		
	modbus_reg_write(GXHTC3_CONFIG_HUM_K_H_REG,(uint16_t *)&GXHTC3_config.humidity_k,1);
	modbus_reg_write(GXHTC3_CONFIG_HUM_K_L_REG,((uint16_t *)&GXHTC3_config.humidity_k)+1,1);
	modbus_reg_write(GXHTC3_CONFIG_HUM_B_H_REG,(uint16_t *)&GXHTC3_config.humidity_b,1);
	modbus_reg_write(GXHTC3_CONFIG_HUM_B_L_REG,((uint16_t *)&GXHTC3_config.humidity_b)+1,1);
		
	modbus_reg_read_no_reverse(GXHTC3_CONFIG_TEMP_K_H_REG,GXHTC3_calibration_table,8);
	
}

void GXHTC3_calibration_check(void)
{
	uint16_t calibration[8] = {0};
	modbus_reg_read_no_reverse(GXHTC3_CONFIG_TEMP_K_H_REG,calibration,8);
	if(0 != memcmp(GXHTC3_calibration_table,calibration,sizeof(uint16_t)*8)){
		memcpy(GXHTC3_calibration_table,calibration,sizeof(uint16_t)*8);
		modbus_reg_read(GXHTC3_CONFIG_TEMP_K_H_REG,(uint16_t *)&GXHTC3_config.temperature_k,1);
		modbus_reg_read(GXHTC3_CONFIG_TEMP_K_L_REG,((uint16_t *)&GXHTC3_config.temperature_k)+1,1);
		modbus_reg_read(GXHTC3_CONFIG_TEMP_B_H_REG,(uint16_t *)&GXHTC3_config.temperature_b,1);
		modbus_reg_read(GXHTC3_CONFIG_TEMP_B_L_REG,((uint16_t *)&GXHTC3_config.temperature_b)+1,1);
		
		modbus_reg_read(GXHTC3_CONFIG_HUM_K_H_REG,(uint16_t *)&GXHTC3_config.humidity_k,1);
		modbus_reg_read(GXHTC3_CONFIG_HUM_K_L_REG,((uint16_t *)&GXHTC3_config.humidity_k)+1,1);
		modbus_reg_read(GXHTC3_CONFIG_HUM_B_H_REG,(uint16_t *)&GXHTC3_config.humidity_b,1);
		modbus_reg_read(GXHTC3_CONFIG_HUM_B_L_REG,((uint16_t *)&GXHTC3_config.humidity_b)+1,1);
		GXHTC3_config_param_save();
	}else{;}	
	
}



/**************************************************************************************************************
	GXHTC3发送命令
**************************************************************************************************************/
uint8_t GXHTC3_device_send_cmd(GXHTC3_device_t *GXHTC3_dev,uint16_t cmd)
{
	uint8_t ack = 0;
	si2c_device_t *si2c_dev = &GXHTC3_dev->i2c_dev;
	uint8_t sed_cmd[2] = {cmd>>8,cmd&0xFF};
	si2c_ops.start(si2c_dev);
	si2c_ops.write_data(si2c_dev,GXHTC3_dev->addr<<1);
	if(si2c_ops.recive_ack(si2c_dev)){
		ack = 1;
	}else{
		ack = 0;
	}
	si2c_ops.write_data(si2c_dev,sed_cmd[0]);
	if(si2c_ops.recive_ack(si2c_dev)){
		ack = 1;
	}else{
		ack = 0;
	}
	si2c_ops.write_data(si2c_dev,sed_cmd[1]);
	if(si2c_ops.recive_ack(si2c_dev)){
		ack = 1;
	}else{
		ack = 0;
	}
	si2c_ops.stop(si2c_dev);
	return ack;
}

/**************************************************************************************************************
	GXHTC3读取数据
**************************************************************************************************************/
uint8_t GXHTC3_device_read_data(GXHTC3_device_t *GXHTC3_dev,uint8_t *data,uint8_t len)
{
	uint8_t ack = 0;
	si2c_device_t *si2c_dev = &GXHTC3_dev->i2c_dev;
	
	si2c_ops.start(si2c_dev);
	si2c_ops.write_data(si2c_dev,GXHTC3_dev->addr<<1 | 0x01);
	if(si2c_ops.recive_ack(si2c_dev)){
		ack = 1;
	}else{
		return ack;
	}
	
	for(uint8_t i = 0;i<len;i++)
	{
		data[i] = si2c_ops.read_data(si2c_dev);
		si2c_ops.send_ack(si2c_dev,1);
	}
	si2c_ops.stop(si2c_dev);
	return ack;
}


/**************************************************************************************************************
	GXHTC3唤醒
**************************************************************************************************************/
uint8_t GXHTC3_device_wake_up(GXHTC3_device_t *GXHTC3_dev)
{
	return GXHTC3_device_send_cmd(GXHTC3_dev,GXHTC3_WAKEUP_CMD);
}

/**************************************************************************************************************
	GXHTC3发送测量命令
**************************************************************************************************************/
uint8_t GXHTC3_device_temp_huty_no_stret_normal_measure(GXHTC3_device_t *GXHTC3_dev)
{
	return GXHTC3_device_send_cmd(GXHTC3_dev,GXHTC3_TEMP_HUTY_NO_STRET_NORMAL_MEASURE_CMD);
}


uint8_t crc = 0;


/**************************************************************************************************************
	GXHTC3读取温湿度值
**************************************************************************************************************/
uint8_t GXHTC3_device_read_temp_huty_value(GXHTC3_device_t *GXHTC3_dev)
{
	uint8_t read_buf[6] = {0};
	
	GXHTC3_device_read_data(GXHTC3_dev,read_buf,6);
	
	
	GXHTC3_dev->temperature = read_buf[0]<<8 |read_buf[1];
	GXHTC3_dev->humidity = read_buf[3]<<8 | read_buf[4];
	
	crc = calculate_crc8(read_buf,2);
	if(crc != read_buf[2])	return 0;
	crc = calculate_crc8(&read_buf[3],2);
	if(crc != read_buf[5])	return 0;
	
	GXHTC3_dev->temperature_value = ((float)GXHTC3_dev->temperature)/65536*175-45;
	GXHTC3_dev->humidity_value = ((float)GXHTC3_dev->humidity)/65536*100;
	
	GXHTC3_dev->temperature_value = GXHTC3_dev->temperature_value*GXHTC3_config.temperature_k + GXHTC3_config.temperature_b;
	GXHTC3_dev->humidity_value = GXHTC3_dev->humidity_value*GXHTC3_config.humidity_k + GXHTC3_config.humidity_b;
	
	int16_t reg_temp = (int16_t)(GXHTC3_dev->temperature_value*100);
	int16_t reg_hum = (int16_t)(GXHTC3_dev->humidity_value*100);
	modbus_reg_write(ENV_TEMP_REG_ADDR,(uint16_t *)&reg_temp,1);
	modbus_reg_write(HUMIDITY_REG_ADDR,(uint16_t *)&reg_hum,1);
	
	return 1;
}

uint8_t GXHTC3_device_sleep(GXHTC3_device_t *GXHTC3_dev)
{	
	return GXHTC3_device_send_cmd(GXHTC3_dev,GXHTC3_SLEEP_CMD);
}

uint8_t id1[3] = {0};

uint8_t GXHTC3_device_read_device_id(GXHTC3_device_t *GXHTC3_dev)
{
//	sim_i2c_device_t *sim_i2c_dev = &GXHTC3_dev->i2c_dev;
//	uint32_t id = 0x00000000;

	
	GXHTC3_device_send_cmd(GXHTC3_dev,GXHTC3_WAKEUP_CMD);
	
//	HAL_Delay(15);
	
	GXHTC3_device_send_cmd(GXHTC3_dev,GXHTC3_READ_ID_CMD);
	
	GXHTC3_device_read_data(GXHTC3_dev,(uint8_t *)id1,3);
	
//	GXHTC3_dev->device_id = (uint16_t)id;
	GXHTC3_dev->device_id = id1[0]<<8 | id1[1];
	
//	uint8_t crc = calculate_crc8(id1,2);
	
	GXHTC3_device_send_cmd(GXHTC3_dev,GXHTC3_SLEEP_CMD);
	return 0;
}


uint8_t GXHTC3_device_read_temp_huty_value_process(GXHTC3_device_t *GXHTC3_dev)
{
	return 0;
}

/**************************************************************************************************************
	GXHTC3初始化
**************************************************************************************************************/
void GXHTC3_device_init(GXHTC3_device_t *GXHTC3_dev)
{
	si2c_device_t *si2c_dev = &GXHTC3_dev->i2c_dev;
	
	si2c_dev->addr = GXHTC3_I2C_ADDR;
	si2c_dev->scl.periph       = GPIOB;
	si2c_dev->scl.pin		   = GPIO_Pin_6;
	si2c_dev->sda.periph       = GPIOB;
	si2c_dev->sda.pin		   = GPIO_Pin_7;
	
	GXHTC3_dev->addr = GXHTC3_I2C_ADDR;
	GXHTC3_dev->temperature = 0;
	GXHTC3_dev->humidity    = 0;
	GXHTC3_dev->status     = GXHTC3_STATUS_WAKEUP;
	
	RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOB, ENABLE);                    /* GPIOA时钟使能 */
	
	si2c_device_init(si2c_dev);
	
	GXHTC3_process = GXHTC3_PROCESS_SELFCHECK;
	
}

/**************************************************************************************************************
	GXHTC3自检，等待传感器应答
**************************************************************************************************************/
void GXHTC3_device_selfcheck(GXHTC3_device_t *GXHTC3_dev)
{
	if(GXHTC3_device_wake_up(GXHTC3_dev)){
		GXHTC3_process = GXHTC3_PROCESS_WORK;
	}else{;}
}


/**************************************************************************************************************
	GXHTC3温度湿度采集工作流程
**************************************************************************************************************/
void GXHTC3_device_work(GXHTC3_device_t *GXHTC3_dev)
{
	switch(GXHTC3_dev->status)
	{
		case GXHTC3_STATUS_WAKEUP:
			if(GXHTC3_device_wake_up(GXHTC3_dev)){
				GXHTC3_dev->status = GXHTC3_STATUS_MEASURE;
			}else{
				GXHTC3_dev->status = GXHTC3_STATUS_WAKEUP;
			}
			break;
		case GXHTC3_STATUS_READ_ID:
			GXHTC3_device_send_cmd(GXHTC3_dev,GXHTC3_READ_ID_CMD);
			GXHTC3_device_read_data(GXHTC3_dev,(uint8_t *)id1,3);
//			GXHTC3_dev->process = GXHTC3_SLEEP;
			break;
		case GXHTC3_STATUS_MEASURE:
			if(GXHTC3_device_temp_huty_no_stret_normal_measure(GXHTC3_dev)){
				GXHTC3_dev->status = GXHTC3_STATUS_READ_DATA;
			}else{
				GXHTC3_dev->status = GXHTC3_STATUS_WAKEUP;
			}
			break;
		case GXHTC3_STATUS_READ_DATA:
			if(GXHTC3_device_read_temp_huty_value(GXHTC3_dev)){
				GXHTC3_dev->status = GXHTC3_STATUS_SLEEP;
			}else{
				GXHTC3_dev->status = GXHTC3_STATUS_WAKEUP;
			}
			break;
		case GXHTC3_STATUS_SLEEP:
			if(GXHTC3_device_sleep(GXHTC3_dev)){
				GXHTC3_dev->status = GXHTC3_STATUS_WAKEUP;
			}else{
				GXHTC3_dev->status = GXHTC3_STATUS_WAKEUP;
			}
			break;
		default:
			GXHTC3_dev->status = GXHTC3_STATUS_WAKEUP;
			break;
	}
	
}


/**************************************************************************************************************
	GXHTC3温度湿度采集任务回调函数
**************************************************************************************************************/
void GXHTC3_task_callback(void *param)
{
	GXHTC3_device_t *GXHTC3_dev = (GXHTC3_device_t *)param;
	switch(GXHTC3_process)
	{
		case GXHTC3_PROCESS_INIT:
			GXHTC3_config_param_init();
			GXHTC3_device_init(GXHTC3_dev);
			break;
		case GXHTC3_PROCESS_SELFCHECK:
			GXHTC3_device_selfcheck(GXHTC3_dev);
			break;
		case GXHTC3_PROCESS_WORK:
			GXHTC3_calibration_check();
			GXHTC3_device_work(GXHTC3_dev);
			break;
		default:
			break;
	}
	
}


/**************************************************************************************************************
	GXHTC3温度湿度采集任务，检测周期200ms
**************************************************************************************************************/
void GXHTC3_task(void)
{
	static uint32_t start_time = 0,time = 100;
	static uint8_t  start_flag = 0;
	
	if(start_flag == 0){
		start_time = system_tick_get();
		start_flag = 1;
	}
	
	if(system_timer_triggered(start_time,time)){
		start_flag = 0;
		sysTask_publish(GXHTC3_task_callback,&GXHTC3_device);
	}
	
	
}



