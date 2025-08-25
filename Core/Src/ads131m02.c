/*
 * ads131m02.c
 *
 *  Created on: Aug 25, 2025
 *      Author: msuzer
 */

#include "ads131m02.h"
#include "crc16_ccitt.h"
#include "sample_rb.h"
#include <string.h>

static inline void cs_lo(ads_t *a) {
	HAL_GPIO_WritePin(a->cs_port, a->cs_pin, GPIO_PIN_RESET);
}
static inline void cs_hi(ads_t *a) {
	HAL_GPIO_WritePin(a->cs_port, a->cs_pin, GPIO_PIN_SET);
}

static inline uint32_t cmd32(uint16_t cmd) {
	return ((uint32_t) cmd) << 16;
}

ads_dbg_t g_ads_dbg = { 0 };
sample_rb_t g_rb;
uint8_t g_frame_crc_enabled = 1; // try 1; set to 0 if your silicon/setting doesn't append CRC

static uint16_t compute_frame_crc(const volatile uint32_t rxw[4]) {
	// Build 9 bytes: 3 from STATUS, 3 from CH0, 3 from CH1 (ignore CRC word)
	uint8_t b[9];
	// each 24-bit is in bits [31:8]; MSB-first
	b[0] = (uint8_t) (rxw[0] >> 24);
	b[1] = (uint8_t) (rxw[0] >> 16);
	b[2] = (uint8_t) (rxw[0] >> 8);
	b[3] = (uint8_t) (rxw[1] >> 24);
	b[4] = (uint8_t) (rxw[1] >> 16);
	b[5] = (uint8_t) (rxw[1] >> 8);
	b[6] = (uint8_t) (rxw[2] >> 24);
	b[7] = (uint8_t) (rxw[2] >> 16);
	b[8] = (uint8_t) (rxw[2] >> 8);
	return crc16_ccitt_false(0xFFFFu, b, 9);
}

void ADS_Reset(ads_t *a) {
	HAL_GPIO_WritePin(a->rst_port, a->rst_pin, GPIO_PIN_RESET);
	HAL_Delay(2);
	HAL_GPIO_WritePin(a->rst_port, a->rst_pin, GPIO_PIN_SET);
	HAL_Delay(2);
}

void ADS_Init(ads_t *a) {
	a->txw[0] = 0;
	a->txw[1] = 0;
	a->txw[2] = 0;
	a->txw[3] = 0;
	a->dma_busy = false;
	cs_hi(a);

	// HW reset then SW RESET command
	ADS_Reset(a);
	a->txw[0] = cmd32(ADS_CMD_RESET);
	cs_lo(a);
	HAL_SPI_TransmitReceive(a->hspi, (uint8_t*) a->txw, (uint8_t*) a->rxw,
			sizeof(a->txw), 10);
	cs_hi(a);
	HAL_Delay(2);

	ADS_Config_32bit_OSR128(a);
}

void ADS_Config_32bit_OSR128(ads_t *a) {
	// MODE: WLENGTH=32, TIMEOUT enable
	ADS_WriteReg(a, ADS_REG_MODE,
			(uint16_t) (ADS_MODE_WLEN_32 | ADS_MODE_TIMEOUT));
	// CLOCK: HR mode, OSR=128, both channels enabled, TBM=0
	uint16_t clk = (uint16_t) (ADS_CLK_PWR_HR | ADS_CLK_OSR_128 | ADS_CLK_CH0_EN
			| ADS_CLK_CH1_EN);
	ADS_WriteReg(a, ADS_REG_CLOCK, clk);
}

HAL_StatusTypeDef ADS_WriteReg(ads_t *a, uint8_t reg, uint16_t value) {
	uint32_t tx[4] = { cmd32(ADS_CMD_WREG(reg, 0)), ((uint32_t) value) << 16, 0,
			0 };
	uint32_t rx[4];
	cs_lo(a);
	HAL_StatusTypeDef s = HAL_SPI_TransmitReceive(a->hspi, (uint8_t*) tx,
			(uint8_t*) rx, sizeof(tx), 10);
	cs_hi(a);
	return s;
}

HAL_StatusTypeDef ADS_ReadReg(ads_t *a, uint8_t reg, uint16_t *out) {
	uint32_t tx[4] = { cmd32(ADS_CMD_RREG(reg, 0)), 0, 0, 0 };
	uint32_t rx[4];
	cs_lo(a);
	HAL_StatusTypeDef s = HAL_SPI_TransmitReceive(a->hspi, (uint8_t*) tx,
			(uint8_t*) rx, sizeof(tx), 10);
	cs_hi(a);
	if (s == HAL_OK) {
		*out = (uint16_t) (rx[1] >> 16);
	}
	return s;
}

// Kick one NULL frame via DMA (DRDY-driven streaming)
void ADS_StartNullFrameDMA(ads_t *a) {
	if (a->dma_busy)
		return;
	a->txw[0] = cmd32(ADS_CMD_NULL);
	a->txw[1] = 0;
	a->txw[2] = 0;
	a->txw[3] = 0;
	a->dma_busy = true;
	cs_lo(a);
	HAL_SPI_TransmitReceive_DMA(a->hspi, (uint8_t*) a->txw, (uint8_t*) a->rxw,
			sizeof(a->txw));
}

// Called from EXTI0_IRQHandler on DRDY falling
void ADS_OnDrdyISR(ads_t *a) {
	ADS_StartNullFrameDMA(a);
}

// Called from HAL_SPI_TxRxCpltCallback
void ADS_OnSpiTxRxDone(ads_t *a) {
	cs_hi(a);
	a->dma_busy = false;

	// Parse: STATUS, CH0, CH1, CRC (padded to 32b each)
	uint16_t status = (uint16_t) (a->rxw[0] >> 16);
	int32_t c0 = ((int32_t) a->rxw[1]) >> 8;
	if (c0 & 0x00800000)
		c0 |= 0xFF000000;
	int32_t c1 = ((int32_t) a->rxw[2]) >> 8;
	if (c1 & 0x00800000)
		c1 |= 0xFF000000;
	uint16_t crc_rx = (uint16_t) (a->rxw[3] >> 16);

	// Optional CRC check
	uint16_t crc_calc = 0;
	if (g_frame_crc_enabled) {
		crc_calc = compute_frame_crc(a->rxw);
		if (crc_calc != crc_rx)
			g_ads_dbg.crc_bad++;
	}

	// Update "last" values for quick peeks
	a->last_status = status;
	a->last_code_ch0 = c0;
	a->last_code_ch1 = c1;
	a->last_crc = crc_rx;

	// Push to ring buffer (SPSC)
	ads_sample_t s = { .status = status, .ch0_code24 = c0, .ch1_code24 = c1,
			.crc_rx = crc_rx, .crc_calc = crc_calc };
	if (!rb_push_isr(&g_rb, &s)) {
		g_ads_dbg.overflows++;
	}

	g_ads_dbg.frames++;
}

