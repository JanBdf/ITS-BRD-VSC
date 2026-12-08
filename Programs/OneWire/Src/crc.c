#include "crc.h"

uint8_t calc_crc(uint8_t *buf, size_t length) {
    uint8_t crc = 0;

    for (size_t buf_idx=0; buf_idx<length; buf_idx++) {
        crc ^= buf[buf_idx];

        for (int bit_idx=0; bit_idx<8; bit_idx++) {
            if (crc & 1) {
                crc = (crc >> 1) ^ 0x8C;
            } else {
                crc >>= 1;
            }
        }
    }

    return crc;
}
