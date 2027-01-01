#ifndef MCU_HAL_TOUCH_H
#define MCU_HAL_TOUCH_H

/* Experimental Peripheral Core touch contract, version 1. All operations are
 * externally serialized, foreground-only. The board owns acquisition setup,
 * pins, clocks and exclusive peripheral resources. This is not a touch sensing
 * algorithm and does not substitute for the vendor acquisition/processing code.
 */
#include <stdbool.h>
#include <stdint.h>
#include "status.h"
#include "time.h"

#define MCU_HAL_TOUCH_CONTRACT_VERSION 1u
#define MCU_HAL_TOUCH_MAX_SENSORS 32u
#define MCU_HAL_TOUCH_MAX_SCROLLERS 4u
#define MCU_HAL_TOUCH_CAP_BUTTONS UINT32_C(1)
#define MCU_HAL_TOUCH_CAP_SLIDER UINT32_C(2)
#define MCU_HAL_TOUCH_CAP_WHEEL UINT32_C(4)
#define MCU_HAL_TOUCH_CAP_RAW UINT32_C(8)

typedef enum {
    MCU_HAL_TOUCH_SLIDER = 1, MCU_HAL_TOUCH_WHEEL = 2
} mcu_hal_touch_scroller_kind_t;

typedef struct {
    uint32_t sensor_mask;
    mcu_hal_touch_scroller_kind_t kind;
    uint8_t position_bits; /* 1..16; position is 0..(2^bits - 1). */
} mcu_hal_touch_scroller_cap_t;

typedef struct {
    uint32_t features;
    uint32_t sensor_mask;
    uint32_t button_mask; /* Sensor IDs that are independently reported keys. */
    uint8_t scroller_count;
    mcu_hal_touch_scroller_cap_t scrollers[MCU_HAL_TOUCH_MAX_SCROLLERS];
} mcu_hal_touch_caps_t;

typedef struct {
    bool valid;    /* False during calibration/fault/no completed measurement. */
    bool detected;
    uint16_t position; /* Zero if !valid or !detected; never a stale position. */
} mcu_hal_touch_scroller_t;

typedef struct {
    uint32_t valid_sensors, calibrating_sensors, fault_sensors;
    uint32_t buttons;
    mcu_hal_touch_scroller_t scrollers[MCU_HAL_TOUCH_MAX_SCROLLERS];
    /* Meaningful only for valid sensors when RAW is advertised. Units belong
     * to the provider; these are diagnostic signal/reference, not capacitance.
     */
    uint16_t signal[MCU_HAL_TOUCH_MAX_SENSORS];
    uint16_t reference[MCU_HAL_TOUCH_MAX_SENSORS];
} mcu_hal_touch_frame_t;

typedef struct {
    mcu_hal_touch_frame_t frame;
    uint32_t generation; /* Wraps modulo 2^32; equality, not ordering, is useful. */
    mcu_hal_tick_t published_at; /* Foreground publication, not acquisition time. */
} mcu_hal_touch_snapshot_t;

typedef struct {
    /* One bounded foreground progress step. OK supplies a complete new frame;
     * EBUSY means no new frame; any other result invalidates cached data.
     * Must not wait for user input or own an unbounded polling loop. The board
     * must budget its worst-case duration against the output lease and SPI.
     * No callback may re-enter this handle or mutate its capabilities.
     */
    mcu_hal_status_t (*poll)(void *context, mcu_hal_touch_frame_t *frame);
    void (*cancel)(void *context); /* Quiesce in-flight acquisition/bus work. */
} mcu_hal_touch_ops_t;

typedef struct {
    mcu_hal_touch_caps_t caps;
    mcu_hal_touch_ops_t ops;
    void *context;
    mcu_hal_touch_snapshot_t snapshot;
    mcu_hal_tick_t max_age_ticks;
    mcu_hal_status_t health;
    bool bound, has_sample;
} mcu_hal_touch_t;

/* Bind only after the exact board/provider is configured. No hardware or vendor
 * library is initialized implicitly. Storage must initially be zeroed.
 * Inputs and outputs must be separate from the handle. Passing its own caps,
 * ops or snapshot member as a buffer is invalid and leaves the handle intact.
 * A nonzero capability requires a configured, linked provider. The caller must unbind before rebinding.
 */
mcu_hal_status_t mcu_hal_touch_bind(mcu_hal_touch_t *touch,
    const mcu_hal_touch_caps_t *caps, const mcu_hal_touch_ops_t *ops,
    void *context, mcu_hal_tick_t max_age_ticks);
void mcu_hal_touch_unbind(mcu_hal_touch_t *touch);
mcu_hal_status_t mcu_hal_touch_service(mcu_hal_touch_t *touch);
mcu_hal_status_t mcu_hal_touch_capabilities(const mcu_hal_touch_t *touch,
    mcu_hal_touch_caps_t *caps);
/* Never returns stale data as OK. EBUSY = no first sample, ETIMEOUT = stale;
 * a backend error is preserved. A separate output is zeroed on failure.
 */
mcu_hal_status_t mcu_hal_touch_read(const mcu_hal_touch_t *touch,
    mcu_hal_touch_snapshot_t *snapshot);

#endif
