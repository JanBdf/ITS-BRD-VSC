#ifndef CRC_H
#define CRC_H

#include <stddef.h>
#include <stdint.h>

uint8_t calc_crc(void* buf, size_t length);

#endif // CRC_H