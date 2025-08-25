/*
 * ads131m02.h
 *
 *  Created on: Aug 25, 2025
 *      Author: msuzer
 */

#pragma once
#include "stm32f1xx_hal.h"
#include <stdint.h>
#include <stdbool.h>
#include "sample_rb.h"

#ifdef __cplusplus
extern "C" {
#endif

// ====== Opcodes ======
#define ADS_CMD_NULL    0x0000
#define ADS_CMD_RESET   0x0011
#define ADS_CMD_STANDBY 0x0022
#define ADS_CMD_WAKEUP  0x0033
#define ADS_CMD_LOCK    0x0555
#define ADS_CMD_UNLOCK  0x0655
#define ADS_CMD_RREG(a,n) (uint16_t)(0xA000 | (((a)&0x3Fu)<<7) | ((n)&0x7F))
#define ADS_CMD_WREG(a,n) (uint16_t)(0x6000 | (((a)&0x3Fu)<<7) | ((n)&0x7F))

// ====== Registers (subset) ======
#define ADS_REG_MODE    0x02u
#define ADS_REG_CLOCK   0x03u
#define ADS_REG_GAIN1   0x04u
#define ADS_REG_CFG     0x06u
#define ADS_REG_CH0_CFG 0x0Eu
#define ADS_REG_CH1_CFG 0x0Fu

// MODE bits
#define ADS_MODE_WLEN_32   (3u<<8)   // WLENGTH=11b => 32-bit words
#define ADS_MODE_TIMEOUT   (1u<<4)   // enable SPI timeout guard

// CLOCK bits
#define ADS_CLK_PWR_HR     (2u<<0)   // High-Resolution power mode
#define ADS_CLK_OSR_128    (0u<<2)   // OSR=128 (with fMOD=fCLKIN/2)
#define ADS_CLK_TBM        (1u<<5)   // Turbo Boost => OSR=64 (when set)
#define ADS_CLK_CH0_EN     (1u<<8)
#define ADS_CLK_CH1_EN     (1u<<9)

// ====== Option B analog constants ======
#define R_SER_PER_LEG_OHM   220.0f   // each leg
#define R_SER_TOTAL_OHM     (2.0f*R_SER_PER_LEG_OHM)
#define R_BURDEN_OHM        562.0f
#define C_SHUNT_F           47e-9f   // ~6 kHz pole
#define VREF_ADC_V          1.2f     // ADS internal ref if used, Gain=1

// ====== Driver types ======
typedef struct {
	SPI_HandleTypeDef *hspi;
	GPIO_TypeDef *cs_port;
	uint16_t cs_pin;
	GPIO_TypeDef *rst_port;
	uint16_t rst_pin;
	// runtime
	volatile uint32_t rxw[4];   // STATUS, CH0, CH1, CRC  (each padded to 32b)
	uint32_t txw[4];            // command + 3 zeros
	float fs_Hz;                // sample rate (measured)
	volatile int32_t last_code_ch0;
	volatile int32_t last_code_ch1;
	volatile uint16_t last_status;
	volatile uint16_t last_crc;
	volatile bool dma_busy;
} ads_t;

// Debug counters (extern so main can print)
typedef struct {
	volatile uint32_t frames;
	volatile uint32_t crc_bad;
	volatile uint32_t overflows; // mirror of rb.drops snapshots
} ads_dbg_t;

extern ads_dbg_t g_ads_dbg;
extern sample_rb_t g_rb;  // global sample FIFO
extern uint8_t g_frame_crc_enabled; // 0/1 (set to 1 once you confirm CRC is present)

// ====== API ======
void ADS_Init(ads_t *a);
void ADS_Reset(ads_t *a);
void ADS_Config_32bit_OSR128(ads_t *a);
void ADS_StartNullFrameDMA(ads_t *a);          // kicks one frame
void ADS_OnDrdyISR(ads_t *a);                  // call from EXTI0 IRQ
void ADS_OnSpiTxRxDone(ads_t *a);          // call from HAL_SPI_TxRxCpltCallback

// Register access (blocking, during idle)
HAL_StatusTypeDef ADS_WriteReg(ads_t *a, uint8_t reg, uint16_t value);
HAL_StatusTypeDef ADS_ReadReg(ads_t *a, uint8_t reg, uint16_t *out);

// Helpers
static inline float ADS_CodeToVolts(int32_t code24_signed) {
	// 24-bit signed left-aligned in 32; LSB = Vref/Gain/2^23
	return ((float) code24_signed) * (VREF_ADC_V / 8388608.0f); // 2^23
}

#ifdef __cplusplus
}
#endif
