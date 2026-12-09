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
#include <stddef.h>
#include <stdint.h>
#include "crc.h"
#include "error.h"

#define SERIAL_LENGTH 6
#define CONVERSION_TIME 760
#define BITS_PER_BYTE 8
#define TEMP_FACTOR 16.0F

typedef struct {
   uint8_t family_code;
   uint8_t serial_number[SERIAL_LENGTH];
   uint8_t check_sum;
} sensor_rom_t;

typedef struct {
   uint8_t temp_lsb;
   uint8_t temp_msb;
   uint8_t th_reg;
   uint8_t tl_reg;
   uint8_t config_reg;
   uint8_t reserved_ffh;
   uint8_t reserved_none;
   uint8_t reserved_10h;
   uint8_t check_sum;
} sensor_scratchpad_t;

#define CMD_ROM_READ   0x33
#define CMD_ROM_MATCH  0x55
#define CMD_ROM_SKIP   0xCC
#define CMD_ROM_SEARCH 0xF0
#define CMD_CONVERT_T  0x44
#define CMD_SCRATCHPAD 0xBE

static const sensor_rom_t KNOWN_SENSORS[4] = {
   {0x28, {0x62, 0xD3, 0x54, 0x0F, 0x00, 0x00}, 0x2A},
   {0x28, {0x02, 0xC1, 0x54, 0x0F, 0x00, 0x00}, 0x16},
   {0x28, {0x24, 0xDC, 0x54, 0x0F, 0x00, 0x00}, 0x82},
   {0x28, {0x62, 0x90, 0x54, 0x0F, 0x00, 0x00}, 0x8D},
};
static sensor_rom_t sensor_rom;

void print_hex_arr(const void* buf, size_t size) {
   for (size_t idx=0; idx<size; idx++) {
      printf("%02X ", ((uint8_t*)buf)[idx]);
   }
   printf("\n");
}

void get_sensor_info() {
   ow_write_byte(CMD_ROM_READ);
   ow_read_into((uint8_t*)&sensor_rom, sizeof(sensor_rom_t));

   print_hex_arr(&sensor_rom, sizeof(sensor_rom_t));

   if (calc_crc((uint8_t*)&sensor_rom, sizeof(sensor_rom_t))) {
      printf("CRC MISMATCH\n");
   }
}

uint32_t meassure_temp(const sensor_rom_t* sensor) {
   ow_reset();

   ow_write_byte(CMD_ROM_MATCH);
   ow_write_from((uint8_t*)sensor, sizeof(sensor_rom_t));

   ow_write_byte(CMD_CONVERT_T);
   ow_set_power_mode(true);
   delay(CONVERSION_TIME);
   ow_set_power_mode(false);

   ow_reset();

   ow_write_byte(CMD_ROM_MATCH);
   ow_write_from((uint8_t*)sensor, sizeof(sensor_rom_t));

   ow_write_byte(CMD_SCRATCHPAD);
   sensor_scratchpad_t scratchpad;
   ow_read_into((uint8_t*)&scratchpad, sizeof(sensor_scratchpad_t));

   printf("%.02f\t", (double)((scratchpad.temp_msb << BITS_PER_BYTE) | scratchpad.temp_lsb) / TEMP_FACTOR);

   return 0;
}

uint64_t flip_bytes(uint64_t value) {
   for (int i=0; i<8; i++) {
      uint16_t byte = (value >> (i * 8)) & 0xFF;
      value &= ~(0xFFULL << (i * 8));
      
      for (int ii=0; ii<8; ii++) {
         byte |= ((byte >> ii) & 1) << (15 - ii);
      }
      
      value |= (uint64_t)(byte >> 8) << (i * 8);
   }

   return value;
}

void perform_tree_search() {
   uint64_t branch_state = 0;

   while (true) {
      if (!ow_reset()) {
         printf("No sensors attached!\n");
         break;
      }

      ow_write_byte(CMD_ROM_SEARCH);

      bool sensor_left = true;
      int branch_idx = 0;

      for (int bit_idx=63; bit_idx>=0; bit_idx--) {
         uint8_t bit = ow_read_bit();
         uint8_t inv = ow_read_bit();

         if (bit && inv) { // No one left
            branch_state |= UINT64_MAX >> (63 - branch_idx);
            sensor_left = false;
            break;
         } 
         
         if (bit) { // Only 1s left
            branch_state |= 1ULL << bit_idx;
            if (branch_idx == 0) {
               branch_idx = bit_idx;
            }
         } else if (inv) { // Only 0s left
            // branch_state &= ~(1ULL << bit_idx);
            if (branch_idx == 0) {
               branch_idx = bit_idx;
            }
         } else { // Both left
            branch_idx = 0;
         }

         ow_write_bit((branch_state >> bit_idx) & 1);
      }

      if (sensor_left) {
         uint64_t id = flip_bytes(branch_state);
         printf("Found sensor: %08X%08X\n", (uint32_t)(id >> 32), (uint32_t)(id & UINT32_MAX));
         branch_state |= UINT64_MAX >> (63 - branch_idx);
      }

      branch_state++;

      if (branch_state == 0) {
         break;
      }
   }
}

int main(void) {
   initITSboard(); // Initialisierung des ITS Boards

   //GUI_init(DEFAULT_BRIGHTNESS); // Initialisierung des LCD Boards mit Touch
   //TP_Init(false); // Initialisierung des LCD Boards mit Touch
   initTimer();
   ow_init();

   const int POLL_DELAY = 1000;

   // if (!ow_reset()) {
   //    printf("No sensors attached!\n");
   //    while(1) {
   //       HAL_Delay(POLL_DELAY);
   //    }
   // }

   //get_sensor_info();
   perform_tree_search();

   printf("Done searching\n");

   while (1) {
      // for (size_t idx=0; idx<(sizeof(KNOWN_SENSORS) / sizeof(KNOWN_SENSORS[0])); idx++) {
      //    meassure_temp(&KNOWN_SENSORS[idx]);
      // }
      // printf("\n");
      HAL_Delay(POLL_DELAY);
   }
}

// EOF
