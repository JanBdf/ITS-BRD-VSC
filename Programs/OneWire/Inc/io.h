#ifndef IO_H
#define IO_H

#include "stm32f429xx.h"
#include <stdint.h>

typedef enum {
    OPEN_DRAIN,
    PUSH_PULL,
} pin_mode_t;

typedef enum {
    LOW  = 0,
    HIGH = 1,
} pin_state_t;

typedef struct {
    GPIO_TypeDef* bus;
    uint32_t idx;
} pin_t;

void set_pin_mode(pin_t pin, pin_mode_t mode);
pin_mode_t get_pin_mode(pin_t pin);
void set_pin_state(pin_t pin, pin_state_t state);
pin_state_t get_pin_state(pin_t pin);

#endif // IO_H