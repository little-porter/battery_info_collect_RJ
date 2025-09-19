#include "NTC.h"
#include "adc.h"
#include "modbus.h"
#include "average_filter.h"
#include "flash.h"
#include "app_info.h"

#define NTC_TEMP_TABLE		0
#define NTC_RES_TABLE		1

#define NTC_TABLE_SIZE  	181
#define NTC_FIFO_SIZE		5

#define NTC_CONFIG_PARAM_ADDR  	NTC_CONFIG_START_ADDR
#define NTC_TEMPERTURE_REG		BAT_TEMP_REG_ADDR
#define NTC_CONFIG_K_H_REG		0x401D
#define NTC_CONFIG_K_L_REG		0x401E
#define NTC_CONFIG_B_H_REG		0x401F
#define NTC_CONFIG_B_L_REG		0x4020

typedef enum _ntc_process
{
	NTC_INIT = 0,
	NTC_SELFCHECK,
	NTC_CHECK,
}ntc_process_t;

typedef struct _ntc_config_param
{
	float k;
	float b;
	
}ntc_config_param_t;




static float NTC_temperture = 0;
static uint16_t NTC_average_fifo[NTC_FIFO_SIZE] = {0};
static int   NTC_fifo_index = 0;
static uint8_t full_flag = 0;

private ntc_process_t ntc_process = NTC_INIT;

private uint16_t ntc_calibration[4] = {0};
private ntc_config_param_t ntc_config;

/**************************************************************************************************************
	NTC阻值——温度关系表
**************************************************************************************************************/
const float NTC_table[2][NTC_TABLE_SIZE] = {
{	-55,-54,-53,-52,-51,-50,-49,-48,-47,-46,-45,-44,-43,-42,-41,
	-40,-39,-38,-37,-36,-35,-34,-33,-32,-31,-30,-29,-28,-27,-26,
	-25,-24,-23,-22,-21,-20,-19,-18,-17,-16,-15,-14,-13,-12,-11,
	-10, -9, -8, -7, -6, -5, -4, -3, -2, -1,  0,  1,  2,  3,  4,
	  5,  6,  7,  8,  9, 10, 11, 12 ,13, 14, 15, 16, 17, 18 ,19,
	 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34,
	 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49,
	 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64,
	 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79,
	 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94,
	 95, 96, 97, 98, 99,100,101,102,103,104,105,106,107,108,109,
	110,111,112,113,114,115,116,117,118,119,120,121,122,123,124,
	125},
{	1034.6, 959.006, 889.452, 825.419, 766.434, 712.066, 661.926, 615.656, 572.934, 533.466,
	496.983,463.24,  432.015, 403.104, 376.32,  351.495, 328.472, 307.11,  287.279, 268.859,
	251.741,235.826, 221.021, 207.242, 194.412, 182.46,  171.32,  160.932, 151.241, 142.196,
	133.75, 125.859, 118.485, 111.589, 105.139, 99.102,  93.45,   88.156,  83.195,  78.544,
	74.183, 70.091,  66.25,   62.643,  59.255,  56.071,  53.078,  50.263,  47.614,  45.121,
	42.774, 40.563,  38.480,  36.517,  34.665,  32.919,  31.270,  29.715,  28.246,  26.858,
	25.547, 24.307,  23.135,  22.026,  20.977,  19.987,  19.044,  18.154,  17.310 , 16.510 ,
	15.752, 15.034,  14.352,  13.705,  13.090 , 12.507,  11.953,  11.427,  10.927,  10.452,
	10.000, 9.570 ,  9.161,   8.771,   8.401,   8.048,   7.712,   7.391,   7.086,   6.795,
	6.518,  6.254,   6.001,   5.761,   5.531,   5.311,   5.102,   4.902,   4.710 ,  4.528,
	4.353,  4.186,   4.026,   3.874,   3.728,   3.588,   3.454,   3.326,   3.203,   3.085,
	2.973,  2.865,   2.761,   2.662,   2.567,   2.476,   2.388,   2.304,   2.223,   2.146,
	2.072,  2.000 ,  1.932,   1.866,   1.803,   1.742,   1.684,   1.627,   1.573,   1.521,
	1.471,  1.423,   1.377,   1.332,   1.289,   1.248,   1.208,   1.170 ,  1.133,   1.097,
	1.063,  1.030 ,  0.998,   0.968,   0.938,   0.909,   0.882,   0.855,   0.829,   0.805,
	0.781,  0.758,   0.735,   0.714,   0.693,   0.673,   0.653,   0.635,   0.616,   0.599, 
	0.582,  0.565,   0.550 ,  0.534,   0.519,   0.505,   0.491,   0.478,   0.465,   0.452,
	0.440 , 0.428,   0.416,   0.405 , 0.395,   0.384,   0.374,   0.364,   0.355,   0.345,
	0.337}
};

void NTC_config_param_save(void)
{
	/*保存参数*/
	uint8_t reply = 3;
	ntc_config_param_t config_param = {0};
	uint16_t *data = (uint16_t *)&ntc_config;
	uint16_t len = sizeof(ntc_config_param_t);
	while((0 != memcmp(&config_param,&ntc_config,sizeof(ntc_config_param_t))) && (reply--)){
		flash_erase_one_page(NTC_CONFIG_PARAM_ADDR);
		flash_write(NTC_CONFIG_PARAM_ADDR,data,(len+1)/2);
		flash_read(NTC_CONFIG_PARAM_ADDR,(uint8_t *)&config_param,sizeof(ntc_config_param_t));
	}	
}


void NTC_config_param_init(void)
{
	uint32_t k = 0,b = 0;
	flash_read(NTC_CONFIG_PARAM_ADDR,(uint8_t *)&ntc_config,sizeof(ntc_config_param_t));
	memcpy(&k,&ntc_config.k,sizeof(uint32_t));
	memcpy(&b,&ntc_config.b,sizeof(uint32_t));
	
	if((k == 0xFFFFFFFF) || (b == 0xFFFFFFFF)){		//判断
		ntc_config.k = 1.0f;
		ntc_config.b = 0.0f;
		NTC_config_param_save();
	}else{;}
	
	modbus_reg_write(NTC_CONFIG_K_L_REG,(uint16_t *)&ntc_config.k,1);
	modbus_reg_write(NTC_CONFIG_K_H_REG,((uint16_t *)&ntc_config.k)+1,1);
	modbus_reg_write(NTC_CONFIG_B_L_REG,(uint16_t *)&ntc_config.b,1);
	modbus_reg_write(NTC_CONFIG_B_H_REG,((uint16_t *)&ntc_config.b)+1,1);
		
	modbus_reg_read_no_reverse(NTC_CONFIG_K_H_REG,ntc_calibration,4);
}

void NTC_calibration_check(void)
{
	uint16_t calibration[4] = {0};
	modbus_reg_read_no_reverse(NTC_CONFIG_K_H_REG,calibration,4);
	if(0 != memcmp(calibration,ntc_calibration,sizeof(uint16_t)*4)){
		memcpy(ntc_calibration,calibration,sizeof(uint16_t)*4);
		modbus_reg_read(NTC_CONFIG_K_L_REG,(uint16_t *)&ntc_config.k,1);
		modbus_reg_read(NTC_CONFIG_K_H_REG,((uint16_t *)&ntc_config.k)+1,1);
		modbus_reg_read(NTC_CONFIG_B_L_REG,(uint16_t *)&ntc_config.b,1);
		modbus_reg_read(NTC_CONFIG_B_H_REG,((uint16_t *)&ntc_config.b)+1,1);
		NTC_config_param_save();
	}else{;}	
}



/**************************************************************************************************************
	NTC温度计算
	param：ntcRes（ntc传感器阻值）
	return：温度
**************************************************************************************************************/
float NTC_temperture_calculate(float ntcRes)
{
	uint16_t index = NTC_TABLE_SIZE;
	float temp = 0;
	
	for(int i=0; i<NTC_TABLE_SIZE; i++)
	{
		if(ntcRes > NTC_table[NTC_RES_TABLE][i])
		{
			index = i;
			break;
		}
	}
	
	if(index == 0){
		temp = NTC_table[NTC_TEMP_TABLE][index];
	}else if(index == NTC_TABLE_SIZE){
		temp = NTC_table[NTC_TEMP_TABLE][index-1];
	}else{
		temp = NTC_table[NTC_TEMP_TABLE][index] - (ntcRes - NTC_table[NTC_RES_TABLE][index])/(NTC_table[NTC_RES_TABLE][index-1] - NTC_table[NTC_RES_TABLE][index]);
	}
	NTC_temperture = temp;
	return NTC_temperture;
	
}


/**************************************************************************************************************
	NTC初始化
**************************************************************************************************************/
void NTC_init(void)
{
	NTC_average_fifo[NTC_fifo_index++] = get_ntc_ad_value();	//获取ADC值
	if(NTC_fifo_index == NTC_FIFO_SIZE){
		ntc_process = NTC_SELFCHECK;
		NTC_fifo_index = 0;
	}
	NTC_fifo_index %= NTC_FIFO_SIZE;
}


/**************************************************************************************************************
	NTC自检
**************************************************************************************************************/
void NTC_selfcheck(void)
{
	float r = 0;
	uint16_t ntc_ad = get_ntc_ad_value();					//获取ADC值
	ntc_ad = average_filter_uint16_calculate(ntc_ad,NTC_average_fifo,&NTC_fifo_index,NTC_FIFO_SIZE,&full_flag);
	
	float ntc_v = ntc_ad*3.3f/4096;							//计算v
	
	if((3.3f-ntc_v)){
		r = 10*ntc_v/(3.3f-ntc_v);							//计算r		/* v/3.3 = r/(r+10) */
	}else{
		return;
	}
	
	if(r < 2000){											//大于2000kΩ认为是开路状态，没接NTC		
		ntc_process = NTC_CHECK;
	}
}

/**************************************************************************************************************
	NTC温度检测
**************************************************************************************************************/
void NTC_check(void)
{
	float r = 0,temp = 0;
	uint16_t temperture = 0;
	int16_t  i_temperture = 0;
	uint16_t ntc_ad = get_ntc_ad_value();	//获取ADC值
	ntc_ad = average_filter_uint16_calculate(ntc_ad,NTC_average_fifo,&NTC_fifo_index,NTC_FIFO_SIZE,&full_flag);
	
	float ntc_v = ntc_ad*3.3f/4096;				//计算v
	
	if((3.3f-ntc_v)){
		r = 10*ntc_v/(3.3f-ntc_v);					//计算r		/* v/3.3 = r/(r+10) */
	}else{
		return;
	}
	
	temp = NTC_temperture_calculate(r);		//计算温度
	temp = ntc_config.k*temp + ntc_config.b;
	
	i_temperture = (int16_t)(temp * 100);	//温度保留两位小数
	memcpy(&temperture,&i_temperture,2);
	modbus_reg_write(NTC_TEMPERTURE_REG,&temperture,1);
}



/**************************************************************************************************************
	NTC温度采集任务回调函数
**************************************************************************************************************/
void NTC_task_callback(void *param)
{
	switch(ntc_process)
	{
		case NTC_INIT:
			NTC_config_param_init();
			NTC_init();
			break;
		case NTC_SELFCHECK:
			NTC_selfcheck();
			break;
		case NTC_CHECK:
			NTC_calibration_check();
			NTC_check();
			break;
		default:
			ntc_process = NTC_INIT;
			break;
	}
	
}


/**************************************************************************************************************
	NTC温度采集任务，检测周期200ms，滤波周期1s
**************************************************************************************************************/
void NTC_task(void)
{
	static uint32_t start_time = 0,time = 200;
	static uint8_t  start_flag = 0;
	
	if(start_flag == 0){
		start_time = system_tick_get();
		start_flag = 1;
	}
	
	if(system_timer_triggered(start_time,time)){
		start_flag = 0;
		sysTask_publish(NTC_task_callback,NULL);
	}
	
}













