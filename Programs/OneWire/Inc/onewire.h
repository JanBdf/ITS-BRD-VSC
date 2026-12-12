#ifndef ONEWIRE_H
#define ONEWIRE_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "error_handler.h"

#define SERIAL_LENGTH 6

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

typedef struct {
   uint8_t family_code;
   uint8_t serial_number[SERIAL_LENGTH];
   uint8_t check_sum;
} sensor_rom_t;

void ow_send_bit(uint8_t value);
uint8_t ow_recv_bit();
err_t ow_reset();
void ow_init();
void ow_send_byte(uint8_t value);
uint8_t ow_recv_byte();
void ow_recv_into(void* buf, size_t size);
void ow_send_from(const void* buf, size_t size);
void ow_set_power_mode(bool is_on);
err_t ow_get_devices(sensor_rom_t* device_list, int max_devices, int* num_devices);

#endif // ONEWIRE_H
