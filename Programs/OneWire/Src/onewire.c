#include "onewire.h"
#include "error_handler.h"
#include "stm32f429xx.h"
#include <stdint.h>
#include <timer.h>
#include <delay.h>
#include <io.h>
#include <stdio.h>
#include "general.h"

#include "ds18b20.h"

#define US_START        6
#define US_BIT         54
#define US_READ         9
#define US_END         10
#define US_RES_START  480
#define US_RES_READ    70
#define US_RES_END    410

static pin_t pin_power = {GPIOD, 1};
static pin_t pin_io    = {GPIOD, 0};

static void print_hex_arr(const void* buf, size_t size);
static void ow_wait_us(uint32_t timespan);
static uint64_t rbit_64(uint64_t value);

void ow_wait_us(uint32_t timespan) {
    // For timespans that would overflow the counter use delay function (IRQ based)
    if ((UINT32_MAX / TICKS_PER_US) < timespan) {
        delay(timespan / US_PER_MS);
        return;
    }

    uint32_t start = getTimeStamp();
    uint32_t ticks = timespan * TICKS_PER_US;

    while ((getTimeStamp() - start) < ticks) {/* wait */}
}

void ow_send_bit(uint8_t value) {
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

uint8_t ow_recv_bit() {
    set_pin_state(pin_io, LOW);
    ow_wait_us(US_START);
    set_pin_state(pin_io, HIGH);
    ow_wait_us(US_READ);
    pin_state_t value = get_pin_state(pin_io);
    ow_wait_us((US_BIT - US_READ) + US_END);
    return value;
}

err_t ow_reset() {
    set_pin_state(pin_io, LOW);
    ow_wait_us(US_RES_START);
    set_pin_state(pin_io, HIGH);
    ow_wait_us(US_RES_READ);
    pin_state_t value = get_pin_state(pin_io);
    ow_wait_us(US_RES_END);

    return (value == LOW) ? EOK : ERR_NO_DEVICES;
}

void ow_init() {
    set_pin_mode(pin_power, PUSH_PULL);
    set_pin_state(pin_power, HIGH);

    set_pin_mode(pin_io, OPEN_DRAIN);
    set_pin_state(pin_io, HIGH);
}

void ow_send_byte(uint8_t value) {
    for (int bit_idx=0; bit_idx<UINT8_BITS; bit_idx++) {
        ow_send_bit((value >> bit_idx) & 1);
    }
}

uint8_t ow_recv_byte() {
    uint8_t value = 0;

    for (int bit_idx=0; bit_idx<UINT8_BITS; bit_idx++) {
        value |= ow_recv_bit() << bit_idx;
    }

    return value;
}

void ow_recv_into(void* buf, size_t size) {
    for (size_t buf_idx=0; buf_idx<size; buf_idx++) {
        ((uint8_t*)buf)[buf_idx] = ow_recv_byte();
    }
}

void ow_send_from(const void* buf, size_t size) {
    for (size_t buf_idx=0; buf_idx<size; buf_idx++) {
        ow_send_byte(((uint8_t*)buf)[buf_idx]);
    }
}

void ow_set_power_mode(bool is_on) {
    set_pin_mode(pin_io, is_on ? PUSH_PULL : OPEN_DRAIN);
}

void print_hex_arr(const void* buf, size_t size) {
   for (size_t idx=0; idx<size; idx++) {
      printf("%02X ", ((uint8_t*)buf)[idx]);
   }
   printf("\n");
}

uint64_t rbit_64(uint64_t value) {
   return ((uint64_t)__RBIT((uint32_t)value) << UINT32_BITS) | __RBIT((uint32_t)(value >> UINT32_BITS));
}

err_t ow_get_devices(sensor_rom_t* device_list, int max_devices, int* num_devices) {
    uint64_t branch_state = 0;
    int num_sensors = 0;

    while (true) {
        RETURN_ON_ERROR(ow_reset());

        ow_send_byte(CMD_ROM_SEARCH);

        bool sensor_left = true;
        int branch_idx = 0;

        for (int bit_idx=(UINT64_BITS - 1); bit_idx>=0; bit_idx--) {
            uint8_t bit = ow_recv_bit();
            uint8_t inv = ow_recv_bit();

            if (bit && inv) { // No one left
                branch_state |= UINT64_MAX >> ((UINT64_BITS - 1) - branch_idx);
                sensor_left = false;
                break;
            } 
            
            if (bit) { // Only 1s left
                branch_state |= 1ULL << bit_idx;
                if (branch_idx == 0) {
                    branch_idx = bit_idx;
                }
            } else if (inv) { // Only 0s left
                if (branch_idx == 0) {
                    branch_idx = bit_idx;
                }
            } else { // Both left
                branch_idx = 0;
            }

            ow_send_bit((branch_state >> bit_idx) & 1ULL);
        }

        if (sensor_left) {
            *(uint64_t*)&device_list[num_sensors] = rbit_64(branch_state);
            //  printf("Found sensor: ");
            //  print_hex_arr(&device_list[num_sensors], sizeof(device_list[0]));
            num_sensors++;

            if (num_sensors >= max_devices) {
                printf("Max number of devices reached\n");
                break;
            }

            branch_state |= UINT64_MAX >> ((UINT64_BITS - 1) - branch_idx);
        }

        branch_state++;

        if (branch_state == 0) {
            break;
        }
    }

    if (num_devices != NULL) {
        *num_devices = num_sensors;
    }

    return EOK;
}
