#ifndef MAIN_H
#define MAIN_H
#include <stdint.h>
/* This fixture intentionally declares only the names needed by the scanner.
 * It is not intended to compile as an STM32 firmware project. */
typedef struct { uint32_t dummy; } GPIO_InitTypeDef;
typedef struct { uint32_t dummy; } SPI_HandleTypeDef;
typedef struct { uint32_t dummy; } I2C_HandleTypeDef;
typedef struct { uint32_t dummy; } ADC_HandleTypeDef;
typedef struct { uint32_t dummy; } TIM_HandleTypeDef;
typedef struct { uint32_t dummy; } IWDG_HandleTypeDef;
typedef struct { uint32_t dummy; } ETH_HandleTypeDef;
typedef struct { uint32_t dummy; } QSPI_HandleTypeDef;
typedef struct { uint32_t dummy; } QSPI_CommandTypeDef;
typedef struct { uint32_t dummy; } SAI_HandleTypeDef;
#define GPIOA ((void*)0)
#define GPIO_PIN_4 4u
#define GPIO_PIN_SET 1u
#define GPIO_PIN_RESET 0u
#define TIM_CHANNEL_1 1u
#define I2C_MEMADD_SIZE_8BIT 1u
#define I2C_MEMADD_SIZE_16BIT 2u
#define ADC_SINGLE_ENDED 0u
#endif
