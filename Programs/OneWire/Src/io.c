#include "io.h"

#define PIN_MASK(pin) (1U << (pin))

void set_pin_mode(pin_t pin, pin_mode_t mode) {
    if (mode == OPEN_DRAIN) {
        pin.bus->OTYPER |=  PIN_MASK(pin.idx);
    } else if (mode == PUSH_PULL) {
        pin.bus->OTYPER &= ~PIN_MASK(pin.idx);
    }
}

pin_mode_t get_pin_mode(pin_t pin) {
    return (pin.bus->OTYPER & PIN_MASK(pin.idx)) ? OPEN_DRAIN : PUSH_PULL;
}

void set_pin_state(pin_t pin, pin_state_t state) {
    uint32_t mask = PIN_MASK(pin.idx);

    if (state == LOW) {
        mask <<= GPIO_BSRR_BR0_Pos;
    }

    pin.bus->BSRR = mask;
}

pin_state_t get_pin_state(pin_t pin) {
    return (pin.bus->IDR & PIN_MASK(pin.idx)) >> pin.idx;
}
