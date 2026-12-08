/**
 ******************************************************************************
 * @file    main.c
 * @author  Jan Bittendorf
 * @brief   Displays temperature from multiple one wire DS18B20 sensors.
 ******************************************************************************
 */
/* Includes ------------------------------------------------------------------*/

#include "LCD_GUI.h"
#include "LCD_Touch.h"
#include "delay.h"
#include "init.h"
#include "lcd.h"
#include "stm32f4xx_hal.h"
#include "timer.h"
#include "onewire.h"
#include "stdio.h"
#include <stdint.h>
#include "crc.h"
#include "error.h"

#define SERIAL_LENGTH 6

typedef struct {
   uint8_t family_code;
   uint8_t serial_number[SERIAL_LENGTH];
   uint8_t check_sum;
} sensor_info_t;

#define CMD_ROM_READ   0x33
#define CMD_ROM_MATCH  0x55
#define CMD_CONVERT_T  0x44
#define CMD_SCRATCHPAD 0xBE

sensor_info_t sensor_info;

void get_sensor_info() {
   ow_write_byte(CMD_ROM_READ);
   ow_read_into((uint8_t*)&sensor_info, sizeof(sensor_info_t));

   if (calc_crc((uint8_t*)&sensor_info, sizeof(sensor_info_t))) {
      printf("CRC MISMATCH\n");
   }
}

uint32_t meassure_temp() {
   ow_reset();

   ow_write_byte(CMD_ROM_MATCH);
   ow_write_from((uint8_t*)&sensor_info, sizeof(sensor_info_t));

   ow_write_byte(CMD_CONVERT_T);
   ow_set_power_mode(true);
   delay(760);
   ow_set_power_mode(false);

   ow_reset();

   ow_write_byte(CMD_ROM_MATCH);
   ow_write_from((uint8_t*)&sensor_info, sizeof(sensor_info_t));

   ow_write_byte(CMD_SCRATCHPAD);

   const int SCRATCHPAD_SIZE = 9;
   uint8_t scratchpad[SCRATCHPAD_SIZE];
   ow_read_into(scratchpad, sizeof(scratchpad));

   for (int idx=0; idx<SCRATCHPAD_SIZE; idx++) {
      printf("%02X ", scratchpad[idx]);
   }

   printf("\n");
   return 0;
}

int main(void) {
   initITSboard(); // Initialisierung des ITS Boards

   //GUI_init(DEFAULT_BRIGHTNESS); // Initialisierung des LCD Boards mit Touch
   //TP_Init(false); // Initialisierung des LCD Boards mit Touch
   initTimer();
   ow_init();

   if (!ow_reset()) {
      printf("No sensors attached!\n");
   } else {
      get_sensor_info();
      meassure_temp();
   }

   const int POLL_DELAY = 10000;
   while (1) {
      HAL_Delay(POLL_DELAY);
   }
}

// EOF
