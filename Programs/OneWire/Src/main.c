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
#include "cmsis_armclang.h"
#include "delay.h"
#include "init.h"
#include "lcd.h"
#include "stm32f4xx_hal.h"
#include "timer.h"
#include "onewire.h"
#include "stdio.h"
#include <stddef.h>
#include <stdint.h>
#include "crc.h"
#include "error.h"
#include "general.h"

#include "ds18b20.h"

#define MAX_DEVICE_COUNT 8

static int num_sensors;
static sensor_rom_t know_sensors[MAX_DEVICE_COUNT];

uint32_t meassure_temp(const sensor_rom_t* sensor) {
   ow_reset();

   ow_send_byte(CMD_ROM_MATCH);
   ow_send_from((uint8_t*)sensor, sizeof(sensor_rom_t));

   ow_send_byte(CMD_CONVERT_T);
   ow_set_power_mode(true);
   delay(CONVERSION_TIME);
   ow_set_power_mode(false);

   ow_reset();

   ow_send_byte(CMD_ROM_MATCH);
   ow_send_from(sensor, sizeof(sensor_rom_t));

   ow_send_byte(CMD_SCRATCHPAD);
   sensor_scratchpad_t scratchpad;
   ow_recv_into(&scratchpad, sizeof(sensor_scratchpad_t));

   printf("%.02f\t", (double)((scratchpad.temp_msb << UINT8_BITS) | scratchpad.temp_lsb) / TEMP_FACTOR);

   return 0;
}

int main(void) {
   initITSboard(); // Initialisierung des ITS Boards

   GUI_init(DEFAULT_BRIGHTNESS); // Initialisierung des LCD Boards mit Touch
   TP_Init(false); // Initialisierung des LCD Boards mit Touch
   initTimer();
   ow_init();

   num_sensors = ow_get_devices(know_sensors, MAX_DEVICE_COUNT);

   while (1) {
      for (int idx=0; idx<num_sensors; idx++) {
         meassure_temp(&know_sensors[idx]);
      }
      printf("\n");
   }
}

// EOF
