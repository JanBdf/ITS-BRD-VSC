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
#include "error_handler.h"
#include "init.h"
#include "lcd.h"
#include "stm32f4xx_hal.h"
#include "timer.h"
#include "onewire.h"
#include "stdio.h"
#include <stdint.h>
#include <string.h>
#include "crc.h"
#include "error.h"
#include "general.h"

#include "ds18b20.h"

#define MAX_DEVICE_COUNT 8
#define MAX_NUM_WIDTH 7
#define MAX_RETRIES 3
#define POLL_DELAY 1000

static int num_sensors;
static sensor_rom_t known_sensors[MAX_DEVICE_COUNT];
static int lcd_y;

err_t meassure_temp(const sensor_rom_t* sensor, double* temp) {
   int retries = 0;
   sensor_scratchpad_t scratchpad;

   RETURN_ON_ERROR(ow_reset()); 

   ow_send_byte(CMD_ROM_MATCH);
   ow_send_from((uint8_t*)sensor, sizeof(sensor_rom_t));

   ow_send_byte(CMD_CONVERT_T);
   ow_set_power_mode(true);
   delay(CONVERSION_TIME);
   ow_set_power_mode(false);

   do {
      RETURN_ON_ERROR(ow_reset());

      ow_send_byte(CMD_ROM_MATCH);
      ow_send_from(sensor, sizeof(sensor_rom_t));

      ow_send_byte(CMD_SCRATCHPAD);
      ow_recv_into(&scratchpad, sizeof(sensor_scratchpad_t));
   } while ((retries++ < MAX_RETRIES) && calc_crc(&scratchpad, sizeof(sensor_scratchpad_t)));

   if (retries == MAX_RETRIES) {
      return ERR_DATA_INVALID;
   }

   *temp = (double)((scratchpad.temp_msb << UINT8_BITS) | scratchpad.temp_lsb) / TEMP_FACTOR;

   return EOK;
}

int main(void) {
   double temp;
   char lcd_buf[MAX_NUM_WIDTH];

   initITSboard(); // Initialisierung des ITS Boards

   GUI_init(DEFAULT_BRIGHTNESS); // Initialisierung des LCD Boards mit Touch
   TP_Init(false); // Initialisierung des LCD Boards mit Touch
   initTimer();
   ow_init();

   while (1) {
      lcd_y = 1;

      if (EOK != ow_get_devices(known_sensors, MAX_DEVICE_COUNT, &num_sensors)) {
         // No devices
         HAL_Delay(POLL_DELAY);
         continue;
      }

      for (int idx=0; idx<num_sensors; idx++) {
         if (EOK != meassure_temp(&known_sensors[idx], &temp)) {
            // No awnser or invalid data
            continue;
         }

         sprintf(lcd_buf, "%.02f", temp);
         lcdGotoXY(1, lcd_y++);
         lcdPrintlnS(lcd_buf);
      }
   }
}

// EOF
