/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    usart.c
  * @brief   This file provides code for the configuration
  *          of the USART instances.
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
/* Includes ------------------------------------------------------------------*/
#include "usart.h"

/* USER CODE BEGIN 0 */

#include <stdlib.h>
#include <stdio.h>

#include "tim.h"
#include "controle.h"

/* USER CODE END 0 */

UART_HandleTypeDef huart2;
DMA_HandleTypeDef hdma_usart2_rx;

/* USART2 init function */

void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

void HAL_UART_MspInit(UART_HandleTypeDef* uartHandle)
{

  GPIO_InitTypeDef GPIO_InitStruct = {0};
  if(uartHandle->Instance==USART2)
  {
  /* USER CODE BEGIN USART2_MspInit 0 */

  /* USER CODE END USART2_MspInit 0 */
    /* USART2 clock enable */
    __HAL_RCC_USART2_CLK_ENABLE();

    __HAL_RCC_GPIOA_CLK_ENABLE();
    /**USART2 GPIO Configuration
    PA2     ------> USART2_TX
    PA3     ------> USART2_RX
    */
    GPIO_InitStruct.Pin = GPIO_PIN_2|GPIO_PIN_3;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* USART2 DMA Init */
    /* USART2_RX Init */
    hdma_usart2_rx.Instance = DMA1_Stream5;
    hdma_usart2_rx.Init.Channel = DMA_CHANNEL_4;
    hdma_usart2_rx.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma_usart2_rx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_usart2_rx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_usart2_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_usart2_rx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
    hdma_usart2_rx.Init.Mode = DMA_NORMAL;
    hdma_usart2_rx.Init.Priority = DMA_PRIORITY_LOW;
    hdma_usart2_rx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_usart2_rx) != HAL_OK)
    {
      Error_Handler();
    }

    __HAL_LINKDMA(uartHandle,hdmarx,hdma_usart2_rx);

    /* USART2 interrupt Init */
    HAL_NVIC_SetPriority(USART2_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
  /* USER CODE BEGIN USART2_MspInit 1 */

  /* USER CODE END USART2_MspInit 1 */
  }
}

void HAL_UART_MspDeInit(UART_HandleTypeDef* uartHandle)
{

  if(uartHandle->Instance==USART2)
  {
  /* USER CODE BEGIN USART2_MspDeInit 0 */

  /* USER CODE END USART2_MspDeInit 0 */
    /* Peripheral clock disable */
    __HAL_RCC_USART2_CLK_DISABLE();

    /**USART2 GPIO Configuration
    PA2     ------> USART2_TX
    PA3     ------> USART2_RX
    */
    HAL_GPIO_DeInit(GPIOA, GPIO_PIN_2|GPIO_PIN_3);

    /* USART2 DMA DeInit */
    HAL_DMA_DeInit(uartHandle->hdmarx);

    /* USART2 interrupt Deinit */
    HAL_NVIC_DisableIRQ(USART2_IRQn);
  /* USER CODE BEGIN USART2_MspDeInit 1 */

  /* USER CODE END USART2_MspDeInit 1 */
  }
}

/* USER CODE BEGIN 1 */

char RX_BUF[RX_MAX] = {0};

void uart_receive_dma() {
	HAL_UARTEx_ReceiveToIdle_DMA(&huart2, (uint8_t *)RX_BUF, RX_MAX);
	__HAL_DMA_DISABLE_IT(huart2.hdmarx, DMA_IT_HT);
}

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size) {
	if (huart->Instance == USART2) {
		char *end;

		switch (RX_BUF[0]) {
			// Duty manuale pour testing
			case 'T':
			case 't':
				float debug = strtof(&RX_BUF[2], &end) / 100.0f;
				__HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, debug * __HAL_TIM_GET_AUTORELOAD(&htim3));
				break;

			// Consigne hauteur
			case 'H':
			case 'h':
				consigne_position = strtof(&RX_BUF[2], &end);

				// Saturation de la consigne pour les limits de deplacement de la masse
				if (consigne_position > 155.0f) {
					consigne_position = 155.0f;
				} else if (consigne_position < 60.0f) {
					consigne_position = 60.0f;
				}

				// ECHO
				//char msg[32] = {0};
				//uint8_t n = 0;
				//n = snprintf(msg, sizeof(msg), "Cons = %.4f\n", consigne_position);

				// Echo
				//HAL_UART_Transmit(&huart2, (uint8_t *)msg, n, 100);
				break;

			// Demarrer boucle de controle
			case 'D':
			case 'd':
				// Timer pour boucle de courant 1 kHz
				HAL_TIM_Base_Start_IT(&htim2);

				// Timer pour boucle de position 12.5 Hz
				HAL_TIM_Base_Start_IT(&htim5);
				break;

			// Arreter boucle de controle
			case 'A':
			case 'a':
				// Timer pour boucle de courant 1 kHz
				HAL_TIM_Base_Stop_IT(&htim2);

				// Timer pour boucle de position 12.5 Hz
				HAL_TIM_Base_Stop_IT(&htim5);

				// Duty PWM en 0%
				duty = 0.0;
				puissance = 0.0f;
				set_pwm_duty(duty);
				break;

			// Changer P du PID
			case 'P':
			case 'p':
				float new_p = strtof(&RX_BUF[2], &end);

				pid_set_p(new_p);
				break;

			// Changer P du PID
			case 'I':
			case 'i':
				float new_i = strtof(&RX_BUF[2], &end);

				pid_set_i(new_i);
				break;

			case 'F':
			case 'f':
				float new_alpha = strtof(&RX_BUF[2], &end);

				iir_set_alpha(new_alpha);
				break;

			default:
				break;
		}

	}

	uart_receive_dma();
}

/* USER CODE END 1 */

