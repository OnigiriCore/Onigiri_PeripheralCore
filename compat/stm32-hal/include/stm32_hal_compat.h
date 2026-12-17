#ifndef STM32_HAL_COMPAT_H
#define STM32_HAL_COMPAT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "mcu_hal/adc.h"
#include "mcu_hal/gpio.h"
#include "mcu_hal/i2c.h"
#include "mcu_hal/pwm.h"
#include "mcu_hal/spi.h"
#include "mcu_hal/status.h"
#include "mcu_hal/time.h"
#include "mcu_hal/wdt.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MCU_HAL_STM32_BLOCKING_PROFILE 1
#define MCU_HAL_STM32_INTERRUPT_PROFILE 1
#define MCU_HAL_STM32_DMA_PROFILE 0

#ifndef ENABLE
#define ENABLE 1u
#endif
#ifndef DISABLE
#define DISABLE 0u
#endif

#define HAL_MAX_DELAY UINT32_C(0xFFFFFFFF)

typedef enum {
    HAL_OK = 0x00u,
    HAL_ERROR = 0x01u,
    HAL_BUSY = 0x02u,
    HAL_TIMEOUT = 0x03u,
} HAL_StatusTypeDef;

typedef enum {
    GPIO_PIN_RESET = 0,
    GPIO_PIN_SET = 1,
} GPIO_PinState;

typedef struct { uint8_t index; } GPIO_TypeDef;
typedef struct { uint8_t index; } SPI_TypeDef;
typedef struct { uint8_t index; } I2C_TypeDef;
typedef struct { uint8_t index; } ADC_TypeDef;
typedef struct { uint8_t index; } TIM_TypeDef;
typedef struct { uint8_t index; } IWDG_TypeDef;

extern GPIO_TypeDef MCU_HAL_STM32_GPIOA;
extern GPIO_TypeDef MCU_HAL_STM32_GPIOB;
extern GPIO_TypeDef MCU_HAL_STM32_GPIOC;
extern GPIO_TypeDef MCU_HAL_STM32_GPIOD;
extern GPIO_TypeDef MCU_HAL_STM32_GPIOE;
extern GPIO_TypeDef MCU_HAL_STM32_GPIOF;
extern GPIO_TypeDef MCU_HAL_STM32_GPIOG;
extern GPIO_TypeDef MCU_HAL_STM32_GPIOH;
extern SPI_TypeDef MCU_HAL_STM32_SPI1;
extern SPI_TypeDef MCU_HAL_STM32_SPI2;
extern I2C_TypeDef MCU_HAL_STM32_I2C1;
extern ADC_TypeDef MCU_HAL_STM32_ADC1;
extern TIM_TypeDef MCU_HAL_STM32_TIM1;
extern TIM_TypeDef MCU_HAL_STM32_TIM3;
extern IWDG_TypeDef MCU_HAL_STM32_IWDG;

#define GPIOA (&MCU_HAL_STM32_GPIOA)
#define GPIOB (&MCU_HAL_STM32_GPIOB)
#define GPIOC (&MCU_HAL_STM32_GPIOC)
#define GPIOD (&MCU_HAL_STM32_GPIOD)
#define GPIOE (&MCU_HAL_STM32_GPIOE)
#define GPIOF (&MCU_HAL_STM32_GPIOF)
#define GPIOG (&MCU_HAL_STM32_GPIOG)
#define GPIOH (&MCU_HAL_STM32_GPIOH)
#define SPI1  (&MCU_HAL_STM32_SPI1)
#define SPI2  (&MCU_HAL_STM32_SPI2)
#define I2C1  (&MCU_HAL_STM32_I2C1)
#define ADC1  (&MCU_HAL_STM32_ADC1)
#define TIM1  (&MCU_HAL_STM32_TIM1)
#define TIM3  (&MCU_HAL_STM32_TIM3)
#define IWDG  (&MCU_HAL_STM32_IWDG)

#define GPIO_PIN_0  UINT16_C(0x0001)
#define GPIO_PIN_1  UINT16_C(0x0002)
#define GPIO_PIN_2  UINT16_C(0x0004)
#define GPIO_PIN_3  UINT16_C(0x0008)
#define GPIO_PIN_4  UINT16_C(0x0010)
#define GPIO_PIN_5  UINT16_C(0x0020)
#define GPIO_PIN_6  UINT16_C(0x0040)
#define GPIO_PIN_7  UINT16_C(0x0080)
#define GPIO_PIN_8  UINT16_C(0x0100)
#define GPIO_PIN_9  UINT16_C(0x0200)
#define GPIO_PIN_10 UINT16_C(0x0400)
#define GPIO_PIN_11 UINT16_C(0x0800)
#define GPIO_PIN_12 UINT16_C(0x1000)
#define GPIO_PIN_13 UINT16_C(0x2000)
#define GPIO_PIN_14 UINT16_C(0x4000)
#define GPIO_PIN_15 UINT16_C(0x8000)
#define GPIO_PIN_All UINT16_C(0xFFFF)

#define GPIO_MODE_INPUT      0u
#define GPIO_MODE_OUTPUT_PP  1u
#define GPIO_MODE_OUTPUT_OD  2u
#define GPIO_MODE_AF_PP      3u
#define GPIO_MODE_AF_OD      4u
#define GPIO_MODE_ANALOG     5u
#define GPIO_NOPULL          0u
#define GPIO_PULLUP          1u
#define GPIO_PULLDOWN        2u
#define GPIO_SPEED_FREQ_LOW       0u
#define GPIO_SPEED_FREQ_MEDIUM    1u
#define GPIO_SPEED_FREQ_HIGH      2u
#define GPIO_SPEED_FREQ_VERY_HIGH 3u

typedef struct {
    uint32_t Pin;
    uint32_t Mode;
    uint32_t Pull;
    uint32_t Speed;
    uint32_t Alternate;
} GPIO_InitTypeDef;

#define SPI_MODE_MASTER 1u
#define SPI_MODE_SLAVE  2u
#define SPI_DIRECTION_2LINES 0u
#define SPI_DATASIZE_8BIT 8u
#define SPI_DATASIZE_16BIT 16u
#define SPI_POLARITY_LOW 0u
#define SPI_POLARITY_HIGH 1u
#define SPI_PHASE_1EDGE 0u
#define SPI_PHASE_2EDGE 1u
#define SPI_NSS_SOFT 0u
#define SPI_NSS_HARD_INPUT 1u
#define SPI_NSS_HARD_OUTPUT 2u
#define SPI_FIRSTBIT_MSB 0u
#define SPI_FIRSTBIT_LSB 1u
#define SPI_TIMODE_DISABLE 0u
#define SPI_TIMODE_ENABLE 1u
#define SPI_CRCCALCULATION_DISABLE 0u
#define SPI_CRCCALCULATION_ENABLE 1u
#define SPI_BAUDRATEPRESCALER_2 2u
#define SPI_BAUDRATEPRESCALER_4 4u
#define SPI_BAUDRATEPRESCALER_8 8u
#define SPI_BAUDRATEPRESCALER_16 16u
#define SPI_BAUDRATEPRESCALER_32 32u
#define SPI_BAUDRATEPRESCALER_64 64u
#define SPI_BAUDRATEPRESCALER_128 128u
#define SPI_BAUDRATEPRESCALER_256 256u

#define HAL_SPI_ERROR_NONE 0u
#define HAL_SPI_ERROR_MODF (1u << 0)
#define HAL_SPI_ERROR_OVR  (1u << 2)
#define HAL_SPI_ERROR_FLAG (1u << 5)

typedef struct {
    uint32_t Mode;
    uint32_t Direction;
    uint32_t DataSize;
    uint32_t CLKPolarity;
    uint32_t CLKPhase;
    uint32_t NSS;
    uint32_t BaudRatePrescaler;
    uint32_t FirstBit;
    uint32_t TIMode;
    uint32_t CRCCalculation;
    uint32_t CRCPolynomial;
} SPI_InitTypeDef;

typedef enum {
    HAL_SPI_STATE_RESET = 0x00u,
    HAL_SPI_STATE_READY = 0x01u,
    HAL_SPI_STATE_BUSY = 0x02u,
    HAL_SPI_STATE_ERROR = 0x06u,
} HAL_SPI_StateTypeDef;

typedef struct {
    SPI_TypeDef *Instance;
    SPI_InitTypeDef Init;
    HAL_SPI_StateTypeDef State;
    uint32_t ErrorCode;
    bool CompatOpen;
    mcu_hal_spi_config_t CompatConfig;
} SPI_HandleTypeDef;

#define I2C_ADDRESSINGMODE_7BIT 7u
#define I2C_ADDRESSINGMODE_10BIT 10u
#define I2C_DUTYCYCLE_2 2u
#define I2C_DUTYCYCLE_16_9 16u
#define I2C_DUALADDRESS_DISABLE 0u
#define I2C_DUALADDRESS_ENABLE 1u
#define I2C_GENERALCALL_DISABLE 0u
#define I2C_GENERALCALL_ENABLE 1u
#define I2C_NOSTRETCH_DISABLE 0u
#define I2C_NOSTRETCH_ENABLE 1u
#define I2C_MEMADD_SIZE_8BIT 1u
#define I2C_MEMADD_SIZE_16BIT 2u
#define HAL_I2C_ERROR_NONE 0u
#define HAL_I2C_ERROR_BERR (1u << 0)
#define HAL_I2C_ERROR_ARLO (1u << 1)
#define HAL_I2C_ERROR_AF   (1u << 2)
#define HAL_I2C_ERROR_TIMEOUT (1u << 5)

typedef struct {
    uint32_t ClockSpeed;
    uint32_t DutyCycle;
    uint32_t OwnAddress1;
    uint32_t AddressingMode;
    uint32_t DualAddressMode;
    uint32_t OwnAddress2;
    uint32_t GeneralCallMode;
    uint32_t NoStretchMode;
    uint32_t Timing;
} I2C_InitTypeDef;

typedef enum {
    HAL_I2C_STATE_RESET = 0x00u,
    HAL_I2C_STATE_READY = 0x01u,
    HAL_I2C_STATE_BUSY = 0x02u,
    HAL_I2C_STATE_ERROR = 0x03u,
} HAL_I2C_StateTypeDef;

typedef struct {
    I2C_TypeDef *Instance;
    I2C_InitTypeDef Init;
    HAL_I2C_StateTypeDef State;
    uint32_t ErrorCode;
    bool CompatOpen;
    mcu_hal_i2c_config_t CompatConfig;
} I2C_HandleTypeDef;

#define ADC_RESOLUTION_12B 12u
#define ADC_RESOLUTION_10B 10u
#define ADC_CHANNEL_0 0u
#define ADC_CHANNEL_1 1u
#define ADC_CHANNEL_2 2u
#define ADC_CHANNEL_3 3u
#define ADC_CHANNEL_4 4u
#define ADC_CHANNEL_5 5u
#define ADC_CHANNEL_6 6u
#define ADC_CHANNEL_7 7u
#define ADC_REGULAR_RANK_1 1u
#define ADC_SOFTWARE_START 0u
#define ADC_SAMPLETIME_3CYCLES 3u
#define ADC_SAMPLETIME_15CYCLES 15u
#define ADC_SAMPLETIME_56CYCLES 56u

typedef struct {
    uint32_t Resolution;
    uint32_t ScanConvMode;
    uint32_t ContinuousConvMode;
    uint32_t ExternalTrigConv;
} ADC_InitTypeDef;

typedef struct {
    uint32_t Channel;
    uint32_t Rank;
    uint32_t SamplingTime;
} ADC_ChannelConfTypeDef;

typedef struct {
    ADC_TypeDef *Instance;
    ADC_InitTypeDef Init;
    uint32_t State;
    uint32_t ErrorCode;
    uint32_t CompatChannel;
    uint32_t CompatValue;
    bool CompatOpen;
    bool CompatValueReady;
    mcu_hal_adc_config_t CompatConfig;
} ADC_HandleTypeDef;

#define TIM_COUNTERMODE_UP 0u
#define TIM_COUNTERMODE_CENTERALIGNED1 1u
#define TIM_COUNTERMODE_CENTERALIGNED2 2u
#define TIM_COUNTERMODE_CENTERALIGNED3 3u
#define TIM_OCMODE_PWM1 1u
#define TIM_OCMODE_PWM2 2u
#define TIM_OCPOLARITY_HIGH 0u
#define TIM_OCPOLARITY_LOW 1u
#define TIM_OCFAST_DISABLE 0u
#define TIM_CHANNEL_1 0u
#define TIM_CHANNEL_2 1u
#define TIM_CHANNEL_3 2u
#define TIM_CHANNEL_4 3u

typedef struct {
    uint32_t Prescaler;
    uint32_t CounterMode;
    uint32_t Period;
    uint32_t ClockDivision;
    uint32_t RepetitionCounter;
    uint32_t AutoReloadPreload;
} TIM_Base_InitTypeDef;

typedef struct {
    uint32_t OCMode;
    uint32_t Pulse;
    uint32_t OCPolarity;
    uint32_t OCNPolarity;
    uint32_t OCFastMode;
    uint32_t OCIdleState;
    uint32_t OCNIdleState;
} TIM_OC_InitTypeDef;

typedef struct {
    TIM_TypeDef *Instance;
    TIM_Base_InitTypeDef Init;
    uint32_t State;
    uint32_t ErrorCode;
    bool CompatOpen[4];
    mcu_hal_pwm_actual_t CompatActual[4];
} TIM_HandleTypeDef;

#define IWDG_PRESCALER_4 4u
#define IWDG_PRESCALER_8 8u
#define IWDG_PRESCALER_16 16u
#define IWDG_PRESCALER_32 32u
#define IWDG_PRESCALER_64 64u
#define IWDG_PRESCALER_128 128u
#define IWDG_PRESCALER_256 256u
#define IWDG_WINDOW_DISABLE UINT32_C(0x0FFF)

typedef struct {
    uint32_t Prescaler;
    uint32_t Reload;
    uint32_t Window;
} IWDG_InitTypeDef;

typedef struct {
    IWDG_TypeDef *Instance;
    IWDG_InitTypeDef Init;
    uint32_t State;
    uint32_t ErrorCode;
} IWDG_HandleTypeDef;

typedef enum {
    MCU_HAL_STM32_GPIO_GENERIC = 0,
    MCU_HAL_STM32_GPIO_PERIPHERAL = 1,
} mcu_hal_stm32_gpio_role_t;

typedef struct {
    uint8_t native_bus;
    uint32_t frequency_hz;
    mcu_hal_tick_t timeout_ticks;
} mcu_hal_stm32_i2c_binding_t;

typedef struct {
    uint8_t native_instance;
    mcu_hal_adc_reference_t reference;
    uint32_t reference_uv;
    uint16_t full_scale;
    mcu_hal_tick_t timeout_ticks;
} mcu_hal_stm32_adc_binding_t;

typedef struct {
    uint8_t native_instance;
    uint32_t source_clock_hz;
    mcu_hal_tick_t timeout_ticks;
} mcu_hal_stm32_tim_binding_t;

void mcu_hal_stm32_reset(void);

mcu_hal_status_t mcu_hal_stm32_gpio_bind(
    GPIO_TypeDef *port,
    uint16_t pin,
    mcu_hal_gpio_t token,
    mcu_hal_stm32_gpio_role_t role);

mcu_hal_status_t mcu_hal_stm32_clock_bind(
    const void *instance,
    uint32_t source_clock_hz);

mcu_hal_status_t mcu_hal_stm32_i2c_bind(
    I2C_TypeDef *instance,
    const mcu_hal_stm32_i2c_binding_t *binding);

mcu_hal_status_t mcu_hal_stm32_adc_bind(
    ADC_TypeDef *instance,
    const mcu_hal_stm32_adc_binding_t *binding);

mcu_hal_status_t mcu_hal_stm32_tim_bind(
    TIM_TypeDef *instance,
    const mcu_hal_stm32_tim_binding_t *binding);

mcu_hal_status_t mcu_hal_stm32_last_status(void);

/*
 * Portable service-driven interrupt profile. Submission is non-blocking, but
 * progress occurs only when mcu_hal_stm32_service() is called. It is not a
 * hardware-IRQ latency or DMA equivalence claim.
 */
void mcu_hal_stm32_service(void);
bool mcu_hal_stm32_service_pending(void);

HAL_StatusTypeDef HAL_Init(void);
uint32_t HAL_GetTick(void);
void HAL_Delay(uint32_t delay_ms);

void HAL_GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *init);
void HAL_GPIO_DeInit(GPIO_TypeDef *port, uint32_t pins);
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin);
void HAL_GPIO_WritePin(
    GPIO_TypeDef *port,
    uint16_t pin,
    GPIO_PinState state);
void HAL_GPIO_TogglePin(GPIO_TypeDef *port, uint16_t pin);

HAL_StatusTypeDef HAL_SPI_Init(SPI_HandleTypeDef *handle);
HAL_StatusTypeDef HAL_SPI_DeInit(SPI_HandleTypeDef *handle);
HAL_StatusTypeDef HAL_SPI_Transmit(
    SPI_HandleTypeDef *handle,
    const uint8_t *data,
    uint16_t size,
    uint32_t timeout);
HAL_StatusTypeDef HAL_SPI_Receive(
    SPI_HandleTypeDef *handle,
    uint8_t *data,
    uint16_t size,
    uint32_t timeout);
HAL_StatusTypeDef HAL_SPI_TransmitReceive(
    SPI_HandleTypeDef *handle,
    const uint8_t *tx,
    uint8_t *rx,
    uint16_t size,
    uint32_t timeout);
HAL_SPI_StateTypeDef HAL_SPI_GetState(const SPI_HandleTypeDef *handle);
uint32_t HAL_SPI_GetError(const SPI_HandleTypeDef *handle);
HAL_StatusTypeDef HAL_SPI_Transmit_IT(
    SPI_HandleTypeDef *handle, const uint8_t *data, uint16_t size);
HAL_StatusTypeDef HAL_SPI_Receive_IT(
    SPI_HandleTypeDef *handle, uint8_t *data, uint16_t size);
HAL_StatusTypeDef HAL_SPI_TransmitReceive_IT(
    SPI_HandleTypeDef *handle, const uint8_t *tx, uint8_t *rx, uint16_t size);
HAL_StatusTypeDef HAL_SPI_Transmit_DMA(
    SPI_HandleTypeDef *handle, const uint8_t *data, uint16_t size);
HAL_StatusTypeDef HAL_SPI_Receive_DMA(
    SPI_HandleTypeDef *handle, uint8_t *data, uint16_t size);
HAL_StatusTypeDef HAL_SPI_TransmitReceive_DMA(
    SPI_HandleTypeDef *handle, const uint8_t *tx, uint8_t *rx, uint16_t size);
void HAL_SPI_IRQHandler(SPI_HandleTypeDef *handle);
void HAL_SPI_TxCpltCallback(SPI_HandleTypeDef *handle);
void HAL_SPI_RxCpltCallback(SPI_HandleTypeDef *handle);
void HAL_SPI_TxRxCpltCallback(SPI_HandleTypeDef *handle);
void HAL_SPI_ErrorCallback(SPI_HandleTypeDef *handle);

HAL_StatusTypeDef HAL_I2C_Init(I2C_HandleTypeDef *handle);
HAL_StatusTypeDef HAL_I2C_DeInit(I2C_HandleTypeDef *handle);
HAL_StatusTypeDef HAL_I2C_Master_Transmit(
    I2C_HandleTypeDef *handle,
    uint16_t address,
    const uint8_t *data,
    uint16_t size,
    uint32_t timeout);
HAL_StatusTypeDef HAL_I2C_Master_Receive(
    I2C_HandleTypeDef *handle,
    uint16_t address,
    uint8_t *data,
    uint16_t size,
    uint32_t timeout);
HAL_StatusTypeDef HAL_I2C_Mem_Write(
    I2C_HandleTypeDef *handle,
    uint16_t address,
    uint16_t memory_address,
    uint16_t memory_address_size,
    const uint8_t *data,
    uint16_t size,
    uint32_t timeout);
HAL_StatusTypeDef HAL_I2C_Mem_Read(
    I2C_HandleTypeDef *handle,
    uint16_t address,
    uint16_t memory_address,
    uint16_t memory_address_size,
    uint8_t *data,
    uint16_t size,
    uint32_t timeout);
HAL_StatusTypeDef HAL_I2C_IsDeviceReady(
    I2C_HandleTypeDef *handle,
    uint16_t address,
    uint32_t trials,
    uint32_t timeout);
HAL_I2C_StateTypeDef HAL_I2C_GetState(const I2C_HandleTypeDef *handle);
uint32_t HAL_I2C_GetError(const I2C_HandleTypeDef *handle);
HAL_StatusTypeDef HAL_I2C_Master_Transmit_IT(
    I2C_HandleTypeDef *handle, uint16_t address, const uint8_t *data, uint16_t size);
HAL_StatusTypeDef HAL_I2C_Master_Receive_IT(
    I2C_HandleTypeDef *handle, uint16_t address, uint8_t *data, uint16_t size);
HAL_StatusTypeDef HAL_I2C_Mem_Read_IT(
    I2C_HandleTypeDef *handle, uint16_t address, uint16_t memory_address,
    uint16_t memory_address_size, uint8_t *data, uint16_t size);
HAL_StatusTypeDef HAL_I2C_Mem_Write_IT(
    I2C_HandleTypeDef *handle, uint16_t address, uint16_t memory_address,
    uint16_t memory_address_size, const uint8_t *data, uint16_t size);
HAL_StatusTypeDef HAL_I2C_Master_Transmit_DMA(
    I2C_HandleTypeDef *handle, uint16_t address, const uint8_t *data, uint16_t size);
HAL_StatusTypeDef HAL_I2C_Master_Receive_DMA(
    I2C_HandleTypeDef *handle, uint16_t address, uint8_t *data, uint16_t size);
HAL_StatusTypeDef HAL_I2C_Mem_Read_DMA(
    I2C_HandleTypeDef *handle, uint16_t address, uint16_t memory_address,
    uint16_t memory_address_size, uint8_t *data, uint16_t size);
void HAL_I2C_EV_IRQHandler(I2C_HandleTypeDef *handle);
void HAL_I2C_ER_IRQHandler(I2C_HandleTypeDef *handle);
void HAL_I2C_MasterTxCpltCallback(I2C_HandleTypeDef *handle);
void HAL_I2C_MasterRxCpltCallback(I2C_HandleTypeDef *handle);
void HAL_I2C_MemRxCpltCallback(I2C_HandleTypeDef *handle);
void HAL_I2C_MemTxCpltCallback(I2C_HandleTypeDef *handle);
void HAL_I2C_ErrorCallback(I2C_HandleTypeDef *handle);
HAL_StatusTypeDef HAL_I2CEx_ConfigAnalogFilter(
    I2C_HandleTypeDef *handle, uint32_t enable);
HAL_StatusTypeDef HAL_I2CEx_ConfigDigitalFilter(
    I2C_HandleTypeDef *handle, uint32_t filter);

HAL_StatusTypeDef HAL_ADC_Init(ADC_HandleTypeDef *handle);
HAL_StatusTypeDef HAL_ADC_DeInit(ADC_HandleTypeDef *handle);
HAL_StatusTypeDef HAL_ADC_ConfigChannel(
    ADC_HandleTypeDef *handle,
    const ADC_ChannelConfTypeDef *config);
HAL_StatusTypeDef HAL_ADC_Start(ADC_HandleTypeDef *handle);
HAL_StatusTypeDef HAL_ADC_PollForConversion(
    ADC_HandleTypeDef *handle,
    uint32_t timeout);
uint32_t HAL_ADC_GetValue(const ADC_HandleTypeDef *handle);
HAL_StatusTypeDef HAL_ADC_Stop(ADC_HandleTypeDef *handle);
HAL_StatusTypeDef HAL_ADC_Start_IT(ADC_HandleTypeDef *handle);
HAL_StatusTypeDef HAL_ADC_Stop_IT(ADC_HandleTypeDef *handle);
HAL_StatusTypeDef HAL_ADC_Start_DMA(
    ADC_HandleTypeDef *handle, uint32_t *data, uint32_t length);
HAL_StatusTypeDef HAL_ADC_Stop_DMA(ADC_HandleTypeDef *handle);
HAL_StatusTypeDef HAL_ADCEx_Calibration_Start(
    ADC_HandleTypeDef *handle, uint32_t mode);
void HAL_ADC_IRQHandler(ADC_HandleTypeDef *handle);
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *handle);
void HAL_ADC_ErrorCallback(ADC_HandleTypeDef *handle);

HAL_StatusTypeDef HAL_TIM_PWM_Init(TIM_HandleTypeDef *handle);
HAL_StatusTypeDef HAL_TIM_PWM_DeInit(TIM_HandleTypeDef *handle);
HAL_StatusTypeDef HAL_TIM_PWM_ConfigChannel(
    TIM_HandleTypeDef *handle,
    const TIM_OC_InitTypeDef *config,
    uint32_t channel);
HAL_StatusTypeDef HAL_TIM_PWM_Start(
    TIM_HandleTypeDef *handle,
    uint32_t channel);
HAL_StatusTypeDef HAL_TIM_PWM_Stop(
    TIM_HandleTypeDef *handle,
    uint32_t channel);
HAL_StatusTypeDef HAL_TIMEx_PWMN_Start(
    TIM_HandleTypeDef *handle, uint32_t channel);
HAL_StatusTypeDef HAL_TIMEx_PWMN_Stop(
    TIM_HandleTypeDef *handle, uint32_t channel);
void mcu_hal_stm32_tim_set_compare(
    TIM_HandleTypeDef *handle,
    uint32_t channel,
    uint32_t compare);
#define __HAL_TIM_SET_COMPARE(handle, channel, compare) \
    mcu_hal_stm32_tim_set_compare((handle), (channel), (compare))

HAL_StatusTypeDef HAL_IWDG_Init(IWDG_HandleTypeDef *handle);
HAL_StatusTypeDef HAL_IWDG_Refresh(IWDG_HandleTypeDef *handle);

#ifdef __cplusplus
}
#endif

#endif
