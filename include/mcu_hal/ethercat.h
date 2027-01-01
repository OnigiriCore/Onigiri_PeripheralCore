#ifndef MCU_HAL_ETHERCAT_H
#define MCU_HAL_ETHERCAT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "status.h"
#include "time.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Microchip LAN9253 EtherCAT Slave Controller (ESC) over MCU_HAL SPI */
#define LAN9253_SPI_CMD_WRITE          0x02u
#define LAN9253_SPI_CMD_READ           0x03u

#define LAN9253_REG_PRAM_RD_FIFO       0x0000u
#define LAN9253_REG_PRAM_WR_FIFO       0x0020u
#define LAN9253_REG_BYTE_TEST          0x0064u
#define LAN9253_REG_HW_CFG             0x0074u
#define LAN9253_REG_ECAT_CSR_DATA      0x0300u
#define LAN9253_REG_ECAT_CSR_CMD       0x0304u
#define LAN9253_REG_ECAT_PRAM_RD_ADDR  0x0308u
#define LAN9253_REG_ECAT_PRAM_RD_CMD   0x030Cu
#define LAN9253_REG_ECAT_PRAM_WR_ADDR  0x0310u
#define LAN9253_REG_ECAT_PRAM_WR_CMD   0x0314u

#define LAN9253_BYTE_TEST_MAGIC        UINT32_C(0x87654321)
#define LAN9253_HW_CFG_READY_BIT       (UINT32_C(1) << 27)
#define LAN9253_CSR_BUSY_BIT           (UINT32_C(1) << 31)
#define LAN9253_CSR_READ_BIT           (UINT32_C(1) << 30)
#define LAN9253_PRAM_BUSY_BIT          (UINT32_C(1) << 31)

/* EtherCAT Core CSR addresses */
#define ECAT_CSR_AL_CONTROL            0x0120u
#define ECAT_CSR_AL_STATUS             0x0130u
#define ECAT_CSR_AL_STATUS_CODE        0x0134u
#define ECAT_CSR_WDT_STATUS            0x0440u

/* Standard EtherCAT Application Layer (AL) states */
#define ECAT_AL_STATE_INIT             UINT32_C(0x01)
#define ECAT_AL_STATE_PREOP            UINT32_C(0x02)
#define ECAT_AL_STATE_SAFEOP           UINT32_C(0x04)
#define ECAT_AL_STATE_OP               UINT32_C(0x08)
#define ECAT_AL_STATE_ERR_IND          UINT32_C(0x10)

#define ECAT_PRAM_RXPDO_ADDR           0x1000u
#define ECAT_PRAM_TXPDO_ADDR           0x1400u

/* CiA 402-style cyclic FOC Process Data Objects (16 bytes each) */
typedef struct {
    uint16_t controlword;
    int16_t target_id_q15;
    int16_t target_iq_q15;
    uint16_t angle_step_u16;
    uint32_t seq;
    uint32_t reserved;
} mcu_hal_ecat_rxpdo_t;

typedef struct {
    uint16_t statusword;
    int16_t actual_id_q15;
    int16_t actual_iq_q15;
    uint16_t duty_u;
    uint16_t duty_v;
    uint16_t duty_w;
    uint32_t fault_mask;
} mcu_hal_ecat_txpdo_t;

typedef struct {
    uint8_t spi_bus;
    mcu_hal_tick_t csr_timeout_ticks;
    uint32_t al_state;
    uint16_t al_status_code;
    bool wdt_ok;
    bool initialized;
    bool legacy_esm_owner; /* fixed-PDO demo only */
    mcu_hal_ecat_rxpdo_t rxpdo;
    mcu_hal_ecat_txpdo_t txpdo;
} mcu_hal_lan9253_t;

mcu_hal_status_t mcu_hal_lan9253_init(mcu_hal_lan9253_t *esc, uint8_t spi_bus,
                                      mcu_hal_tick_t csr_timeout_ticks);
mcu_hal_status_t mcu_hal_lan9253_reg_read32(const mcu_hal_lan9253_t *esc, uint16_t addr, uint32_t *val);
mcu_hal_status_t mcu_hal_lan9253_reg_write32(const mcu_hal_lan9253_t *esc, uint16_t addr, uint32_t val);
mcu_hal_status_t mcu_hal_lan9253_csr_read32(const mcu_hal_lan9253_t *esc, uint16_t csr_addr, uint8_t size, uint32_t *val);
mcu_hal_status_t mcu_hal_lan9253_csr_write32(const mcu_hal_lan9253_t *esc, uint16_t csr_addr, uint8_t size, uint32_t val);

/* Indirect SPI PDI (LAN9252 compatibility mode, PDI_SELECT 0x80).
 * The caller owns SPI configuration and serialization. These functions do
 * not configure SM/FMMU, implement CoE, or advance the EtherCAT AL state.
 * Supported PRAM window is deliberately limited to 0x1000..0x1fff pending
 * hardware confirmation of the contradictory 4/8 KiB datasheet ranges.
 * One operation deadline is checked before/after each SPI transaction;
 * a blocking SPI backend cannot be preempted. On transport failure discard
 * all read data; writes may be partial. Stop using the instance until the
 * application has reset/reinitialized the ESC with outputs inhibited.
 * Never call the legacy cycle when an external stack owns the PDI. */
mcu_hal_status_t mcu_hal_lan9253_pdi_open(mcu_hal_lan9253_t *esc, uint8_t spi_bus,
                                         mcu_hal_tick_t timeout_ticks);
mcu_hal_status_t mcu_hal_lan9253_pdi_read(mcu_hal_lan9253_t *esc, uint16_t address,
                                         uint8_t *data, size_t length);
mcu_hal_status_t mcu_hal_lan9253_pdi_write(mcu_hal_lan9253_t *esc, uint16_t address,
                                          const uint8_t *data, size_t length);

/* Deterministic EtherCAT State Machine transition (also verified in Lean 4) */
uint32_t mcu_hal_ecat_esm_next_state(uint32_t cur_state, uint32_t req_state,
                                     bool wdt_ok, uint32_t fault_mask);
mcu_hal_status_t mcu_hal_lan9253_cycle(mcu_hal_lan9253_t *esc, uint32_t fault_mask);

#ifdef __cplusplus
}
#endif

#endif
