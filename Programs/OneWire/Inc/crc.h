#ifndef CRC_H
#define CRC_H

#include <stddef.h>
#include <stdint.h>

uint8_t calc_crc(uint8_t *buf, size_t length);

#endif // CRC_H