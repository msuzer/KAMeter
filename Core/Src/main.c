/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Main program body
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2025 STMicroelectronics.
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 *
 ******************************************************************************
 */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "dma.h"
#include "spi.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "ads131m02.h"
#include "sample_rb.h"
#include "pwm_agg.h"
#include <stdio.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
ads_t g_ads;
static pwm_agg_t agg0;
static pwm_period_t last0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
void HAL_SPI_TxRxCpltCallback(SPI_HandleTypeDef *hspi) {
	if (hspi == &hspi1) {
		ADS_OnSpiTxRxDone(&g_ads);
	}
}

int _write(int fd, char *ptr, int len) {
	// Never call from ISR / DMA callbacks.
	HAL_UART_Transmit(&huart1, (uint8_t*) ptr, len, 100);
	return len;
}

static void dbg_init_stdout(void) {
	setvbuf(stdout, NULL, _IOLBF, 0); // line-buffered
	setvbuf(stderr, NULL, _IONBF, 0); // unbuffered
}

// Simple wall-clock (ms) using HAL tick
static uint32_t ms_now(void) {
	return HAL_GetTick();
}

typedef struct {
	float Ts;       // sample period (e.g., 1/31250)
	float eps;      // leak term = 2*pi*f_hp*Ts (f_hp~0.3 Hz)
	float k;        // A*s/V (from calibration)
	float x_prev;
	float y_prev;
	float adc_offset_V;
} integ_t;

static integ_t ch0;

static void process_sample_pair(const ads_sample_t *s) {
	// convert CH0 -> volts -> current (via your leaky integrator)
	float vin = ADS_CodeToVolts(s->ch0_code24) - ch0.adc_offset_V;
	float I = (1.0f - ch0.eps) * ch0.y_prev
			+ 0.5f * ch0.Ts * ch0.k * (vin + ch0.x_prev);
	ch0.y_prev = I;
	ch0.x_prev = vin;

	// 1 ms aggregator
	if (pwm_agg_update(&agg0, I)) {
		// optional: nothing here — we’ll read & print once/second from main loop
	}
}

static inline float trap_step(integ_t *s, float x_now) {
	float y = (1.0f - s->eps) * s->y_prev
			+ 0.5f * s->Ts * s->k * (x_now + s->x_prev);
	s->y_prev = y;
	s->x_prev = x_now;
	return y;
}

/* USER CODE END 0 */

/**
 * @brief  The application entry point.
 * @retval int
 */
int main(void) {

	/* USER CODE BEGIN 1 */

	/* USER CODE END 1 */

	/* MCU Configuration--------------------------------------------------------*/

	/* Reset of all peripherals, Initializes the Flash interface and the Systick. */
	HAL_Init();

	/* USER CODE BEGIN Init */

	/* USER CODE END Init */

	/* Configure the system clock */
	SystemClock_Config();

	/* USER CODE BEGIN SysInit */

	/* USER CODE END SysInit */

	/* Initialize all configured peripherals */
	MX_GPIO_Init();
	MX_DMA_Init();
	MX_SPI1_Init();
	MX_USART1_UART_Init();
	/* USER CODE BEGIN 2 */
	dbg_init_stdout();
	printf("\r\n=== ADS131M02 bring-up ===\r\n");

	rb_init(&g_rb);

	// Init driver
	g_ads.hspi = &hspi1;
	g_ads.cs_port = ADS_CS_GPIO_Port;
	g_ads.cs_pin = ADS_CS_Pin;
	g_ads.rst_port = ADS_RESET_GPIO_Port;
	g_ads.rst_pin = ADS_RESET_Pin;
	ADS_Init(&g_ads);

	// Optional: confirm MODE/CLOCK
	uint16_t r;
	ADS_ReadReg(&g_ads, ADS_REG_MODE, &r);
	printf("MODE=0x%04X\r\n", r);
	ADS_ReadReg(&g_ads, ADS_REG_CLOCK, &r);
	printf("CLOCK=0x%04X\r\n", r);

	// Start streaming
	ADS_StartNullFrameDMA(&g_ads);

	// Integrator constants
	ch0.Ts = 1.0f / 31250.0f;   // OSR=128, fMOD=4 MHz => ~31.25 kS/s
	ch0.eps = 2.0f * 3.1415926f * 0.3f * ch0.Ts; // f_hp ~ 0.3 Hz
	ch0.k = 1.0f; // set via calibration later
	ch0.x_prev = ch0.y_prev = 0.0f;
	ch0.adc_offset_V = 0.0f;

	// Stats printing once/second
	uint32_t t0 = ms_now();
	uint32_t last_frames = 0, last_crc_bad = 0, last_overflows = 0;

	pwm_agg_init(&agg0, ch0.Ts, 0.001f);  // 1 ms target
	/* USER CODE END 2 */

	/* Infinite loop */
	/* USER CODE BEGIN WHILE */
	while (1) {
		// Consume any queued samples (no prints here)
		ads_sample_t s;
		while (rb_pop(&g_rb, &s)) {
			// Optionally quick CRC gate: if enabled and mismatch, skip processing
			if (g_frame_crc_enabled && (s.crc_rx != s.crc_calc))
				continue;
			process_sample_pair(&s);
		}

		// pull any finished periods (cheap; no printing here)
		pwm_period_t tmp;
		while (pwm_agg_take(&agg0, &tmp)) {
			last0 = tmp; // keep the most recent period stats (for OLED / debug)
		}

		// Once per second: print stats
		uint32_t t = ms_now();
		if ((t - t0) >= 1000u) {
			uint32_t f = g_ads_dbg.frames;
			uint32_t bad = g_ads_dbg.crc_bad;
			uint32_t of = g_ads_dbg.overflows;   // number of times push failed

			uint32_t df = f - last_frames;
			uint32_t db = bad - last_crc_bad;
			uint32_t dof = of - last_overflows;

			printf(
					"ODR ~ %lu Hz | CRC bad +%lu | RB drops +%lu | win: N=%lu Imean=%.2fA Irms=%.2fA Pk=%.2fA PkPk=%.2fA\r\n",
					(unsigned long) df, (unsigned long) db, (unsigned long) dof,
					(unsigned long) last0.samples, (double) last0.i_mean,
					(double) last0.i_rms, (double) last0.i_pk,
					(double) last0.i_pkpk);

			last_frames = f;
			last_crc_bad = bad;
			last_overflows = of;
			t0 = t;
		}
		/* USER CODE END WHILE */

		/* USER CODE BEGIN 3 */
	}
	/* USER CODE END 3 */
}

/**
 * @brief System Clock Configuration
 * @retval None
 */
void SystemClock_Config(void) {
	RCC_OscInitTypeDef RCC_OscInitStruct = { 0 };
	RCC_ClkInitTypeDef RCC_ClkInitStruct = { 0 };

	/** Initializes the RCC Oscillators according to the specified parameters
	 * in the RCC_OscInitTypeDef structure.
	 */
	RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
	RCC_OscInitStruct.HSEState = RCC_HSE_ON;
	RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
	RCC_OscInitStruct.HSIState = RCC_HSI_ON;
	RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
	RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
	RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
	if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
		Error_Handler();
	}

	/** Initializes the CPU, AHB and APB buses clocks
	 */
	RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
			| RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
	RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
	RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
	RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
	RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

	if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK) {
		Error_Handler();
	}
	HAL_RCC_MCOConfig(RCC_MCO, RCC_MCO1SOURCE_HSE, RCC_MCODIV_1);
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
 * @brief  This function is executed in case of error occurrence.
 * @retval None
 */
void Error_Handler(void) {
	/* USER CODE BEGIN Error_Handler_Debug */
	/* User can add his own implementation to report the HAL error return state */
	__disable_irq();
	while (1) {
	}
	/* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
