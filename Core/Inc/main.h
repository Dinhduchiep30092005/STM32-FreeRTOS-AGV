/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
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
#define LED_BOARD_Pin GPIO_PIN_13
#define LED_BOARD_GPIO_Port GPIOC
#define LINE0_Pin GPIO_PIN_0
#define LINE0_GPIO_Port GPIOA
#define LINE1_Pin GPIO_PIN_1
#define LINE1_GPIO_Port GPIOA
#define LINE2_Pin GPIO_PIN_2
#define LINE2_GPIO_Port GPIOA
#define LINE3_Pin GPIO_PIN_3
#define LINE3_GPIO_Port GPIOA
#define LINE4_Pin GPIO_PIN_4
#define LINE4_GPIO_Port GPIOA
#define FC_L_Pin GPIO_PIN_0
#define FC_L_GPIO_Port GPIOB
#define FC_R_Pin GPIO_PIN_1
#define FC_R_GPIO_Port GPIOB
#define AIN1_Pin GPIO_PIN_12
#define AIN1_GPIO_Port GPIOB
#define AIN2_Pin GPIO_PIN_13
#define AIN2_GPIO_Port GPIOB
#define BIN1_Pin GPIO_PIN_14
#define BIN1_GPIO_Port GPIOB
#define BIN2_Pin GPIO_PIN_15
#define BIN2_GPIO_Port GPIOB
#define LED_GREEN_Pin GPIO_PIN_11
#define LED_GREEN_GPIO_Port GPIOA
#define LED_RED_Pin GPIO_PIN_12
#define LED_RED_GPIO_Port GPIOA
#define BUZZER_Pin GPIO_PIN_15
#define BUZZER_GPIO_Port GPIOA
#define DBG1_Pin GPIO_PIN_3
#define DBG1_GPIO_Port GPIOB
#define DBG2_Pin GPIO_PIN_4
#define DBG2_GPIO_Port GPIOB
#define STBY_Pin GPIO_PIN_5
#define STBY_GPIO_Port GPIOB
#define ENC_L_Pin GPIO_PIN_6
#define ENC_L_GPIO_Port GPIOB
#define ENC_L_EXTI_IRQn EXTI9_5_IRQn
#define ENC_R_Pin GPIO_PIN_7
#define ENC_R_GPIO_Port GPIOB
#define ENC_R_EXTI_IRQn EXTI9_5_IRQn
#define ECHO_Pin GPIO_PIN_8
#define ECHO_GPIO_Port GPIOB
#define ECHO_EXTI_IRQn EXTI9_5_IRQn
#define TRIG_Pin GPIO_PIN_9
#define TRIG_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
