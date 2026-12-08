#include "onewire.h"
#include "stm32f429xx.h"
#include "stm32f4xx_hal.h"
#include "stm32f4xx_hal_gpio.h"
#include <timer.h>
#include <delay.h>
#include <io.h>

#define US_PER_MS 1000
#define BITS_PER_BYTE 8

#define US_START        6
#define US_BIT         54
#define US_READ         9
#define US_END         10
#define US_RES_START  480
#define US_RES_READ    70
#define US_RES_END    410

static pin_t pin_power = {GPIOD, 1};
static pin_t pin_io    = {GPIOD, 0};

void ow_wait_us(uint32_t timespan) {
    // For timespans that would overflow the counter use delay function
    if ((UINT32_MAX / TICKS_PER_US) < timespan) {
        delay(timespan / US_PER_MS);
        return;
    }

    uint32_t start = getTimeStamp();
    uint32_t ticks = timespan * TICKS_PER_US;

    while ((getTimeStamp() - start) < ticks) {/* wait */}
}

void ow_write_bit(uint8_t value) {
    set_pin_state(pin_io, LOW);
    ow_wait_us(US_START);

    if (value) {
        set_pin_state(pin_io, HIGH);
        ow_wait_us(US_BIT + US_END);
    } else {
        ow_wait_us(US_BIT);
        set_pin_state(pin_io, HIGH);
        ow_wait_us(US_END);
    }
}

uint8_t ow_read_bit() {
    set_pin_state(pin_io, LOW);
    ow_wait_us(US_START);
    set_pin_state(pin_io, HIGH);
    ow_wait_us(US_READ);
    pin_state_t value = get_pin_state(pin_io);
    ow_wait_us((US_BIT - US_READ) + US_END);
    return value;
}

uint8_t ow_reset() {
    set_pin_state(pin_io, LOW);
    ow_wait_us(US_RES_START);
    set_pin_state(pin_io, HIGH);
    ow_wait_us(US_RES_READ);
    pin_state_t value = get_pin_state(pin_io);
    ow_wait_us(US_RES_END);
    return value ^ 1;
}

void ow_init() {
    set_pin_mode(pin_power, PUSH_PULL);
    set_pin_state(pin_power, HIGH);

    set_pin_mode(pin_io, OPEN_DRAIN);
    set_pin_state(pin_io, HIGH);
}

void ow_write_byte(uint8_t value) {
    for (int bit_idx=0; bit_idx<BITS_PER_BYTE; bit_idx++) {
        ow_write_bit((value >> bit_idx) & 1);
    }
}

uint8_t ow_read_byte() {
    uint8_t value = 0;

    for (int bit_idx=0; bit_idx<BITS_PER_BYTE; bit_idx++) {
        value |= ow_read_bit() << bit_idx;
    }

    return value;
}

void ow_read_into(uint8_t* buf, size_t size) {
    for (size_t buf_idx=0; buf_idx<size; buf_idx++) {
        buf[buf_idx] = ow_read_byte();
    }
}

void ow_write_from(uint8_t* buf, size_t size) {
    for (size_t buf_idx=0; buf_idx<size; buf_idx++) {
        ow_write_byte(buf[buf_idx]);
    }
}

void ow_set_power_mode(bool is_on) {
    set_pin_mode(pin_io, is_on ? PUSH_PULL : OPEN_DRAIN);
}
