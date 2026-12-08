#ifndef ONEWIRE_H
#define ONEWIRE_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

void ow_write_bit(uint8_t value);
uint8_t ow_read_bit();
uint8_t ow_reset();
void ow_init();
void ow_write_byte(uint8_t value);
uint8_t ow_read_byte();
void ow_read_into(uint8_t* buf, size_t size);
void ow_write_from(uint8_t* buf, size_t size);
void ow_set_power_mode(bool is_on);

#endif // ONEWIRE_H
