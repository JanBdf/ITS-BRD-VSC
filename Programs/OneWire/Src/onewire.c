#include "onewire.h"
#include "stdint.h"
#include "stm32f429xx.h"
#include "stm32f4xx_hal_conf.h"
#include "stm32f4xx_hal_gpio.h"
#include <stddef.h>

typedef enum {
    ZERO = 0,
    ONE  = 1,
} bit_t;

#define OW_PIN_POWER GPIO_PIN_1
#define OW_PIN_IO    GPIO_PIN_0
#define OW_GPIO_BUS  GPIOD

void ow_init() {
    GPIO_InitTypeDef gpio_init = {
        OW_PIN_POWER | OW_PIN_IO,
        GPIO_MODE_OUTPUT_PP,
        GPIO_NOPULL,
        GPIO_SPEED_FREQ_HIGH,
        NULL,
    };
    HAL_GPIO_Init(OW_GPIO_BUS, &gpio_init);
    HAL_GPIO_WritePin(OW_GPIO_BUS, OW_PIN_POWER, GPIO_PIN_SET);
    HAL_GPIO_WritePin(OW_GPIO_BUS, OW_PIN_IO, GPIO_PIN_SET);
}

void ow_set_io_mode(uint32_t mode) {
    if (mode == GPIO_MODE_OUTPUT_PP) {
        OW_GPIO_BUS->OTYPER |=  OW_PIN_IO;
    } else if (mode == GPIO_MODE_OUTPUT_OD) {
        OW_GPIO_BUS->OTYPER &= ~OW_PIN_IO;
    } else {
        // Throw error
    }
}

void ow_write_bit(bit_t value) {
    ow_set_io_mode(GPIO_MODE_OUTPUT_OD);
    HAL_GPIO_ReadPin(OW_GPIO_BUS, OW_PIN_IO);
}
