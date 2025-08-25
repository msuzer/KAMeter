/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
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

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f1xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define ADS_DRDY_Pin GPIO_PIN_0
#define ADS_DRDY_GPIO_Port GPIOB
#define ADS_DRDY_EXTI_IRQn EXTI0_IRQn
#define ADS_CS_Pin GPIO_PIN_1
#define ADS_CS_GPIO_Port GPIOB
#define ADS_RESET_Pin GPIO_PIN_2
#define ADS_RESET_GPIO_Port GPIOB
#define USER_LED1_Pin GPIO_PIN_12
#define USER_LED1_GPIO_Port GPIOA
#define USER_SW1_Pin GPIO_PIN_13
#define USER_SW1_GPIO_Port GPIOA
#define REL_CH1_GND_Pin GPIO_PIN_15
#define REL_CH1_GND_GPIO_Port GPIOA
#define REL_CH1_REF_Pin GPIO_PIN_6
#define REL_CH1_REF_GPIO_Port GPIOB
#define REL_CH0_REF_Pin GPIO_PIN_7
#define REL_CH0_REF_GPIO_Port GPIOB
#define REL_CH0_GND_Pin GPIO_PIN_8
#define REL_CH0_GND_GPIO_Port GPIOB
#define SENSOR_DATA_Pin GPIO_PIN_9
#define SENSOR_DATA_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
