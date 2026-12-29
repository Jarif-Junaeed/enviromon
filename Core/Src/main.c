/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <stdint.h>

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum { I2C_IDLE, I2C_START, I2C_ADDRESS, I2C_TX, I2C_RX } I2CPhase;

typedef struct {
	I2C_TypeDef *i2c;
	uint8_t address;
	const uint8_t *tx;
	uint32_t tx_left;
	uint8_t *rx;
	uint32_t rx_left;
	volatile I2CPhase phase;
	volatile int32_t result;   // 0 = OK, -1 = failed
} I2CBus;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c1;

UART_HandleTypeDef huart1;
UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
const uint32_t BH1750_ADDR = 0x23;
const uint32_t SMALL_TIMEOUT = 10; //ms

volatile uint8_t button_pressed = 0;

uint8_t UART_BUFFER[64] = {0};

I2CBus i2c_bus = {0};
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

static void I2CSetACK(I2C_TypeDef *i2c, uint8_t on) {
	if(on) {
		i2c->CR1 |= I2C_CR1_ACK;
	}
	else {
		i2c->CR1 &= ~I2C_CR1_ACK;
	}
}

static void I2CSetPOS(I2C_TypeDef *i2c, uint8_t on) {
	if(on) {
		i2c->CR1 |= I2C_CR1_POS;
	}
	else {
		i2c->CR1 &= ~I2C_CR1_POS;
	}
}

static void I2CClearADDR(I2C_TypeDef *i2c) {
	(void)i2c->SR1;
	(void)i2c->SR2;
}

static void I2CSendStartIT(I2CBus *bus) {
	bus->phase = I2C_START;

	I2CSetACK(bus->i2c, 1);
	I2CSetPOS(bus->i2c, 0);

	bus->i2c->CR1 |= I2C_CR1_START;
}

static void I2CFinish(I2CBus *bus, int32_t result) {
	bus->i2c->CR2 &= ~(I2C_CR2_ITEVTEN | I2C_CR2_ITBUFEN | I2C_CR2_ITERREN);
	bus->result = result;
	bus->phase = I2C_IDLE;
}

static int32_t I2CTransfer(I2C_TypeDef *i2c, uint8_t address,
                           const uint8_t *tx, uint32_t tx_len,
                           uint8_t *rx, uint32_t rx_len) {
	I2CBus *bus = &i2c_bus;

	if(tx_len == 0 && rx_len == 0) return -1;
	if(bus->phase != I2C_IDLE) return -1;

	uint32_t start = HAL_GetTick();
	while(i2c->SR2 & I2C_SR2_BUSY) {      // previous STOP still finishing
		if(HAL_GetTick() - start > SMALL_TIMEOUT) return -1;
	}

	bus->i2c = i2c;
	bus->address = address;
	bus->tx = tx;
	bus->tx_left = tx_len;
	bus->rx = rx;
	bus->rx_left = rx_len;

	I2CSendStartIT(bus);
	bus->i2c->CR2 |= I2C_CR2_ITEVTEN | I2C_CR2_ITERREN;
	return 0;
}

// Sleeps until the transfer ends
static int32_t I2CWait(uint32_t timeout) {
	I2CBus *bus = &i2c_bus;
	uint32_t start = HAL_GetTick();
	while(bus->phase != I2C_IDLE) {
		if(HAL_GetTick() - start > timeout) {
			I2CFinish(bus, -1);
			bus->i2c->CR1 |= I2C_CR1_STOP;
			break;
		}
		__WFI();
	}
	return bus->result;
}

// DEPRECATED POLLING I2C DRIVER

//static int32_t I2CSendStart(I2C_TypeDef *i2c, uint8_t repeated_start) {
//	uint32_t start = HAL_GetTick();
//	if(!repeated_start) {
//		while(i2c->SR2 & I2C_SR2_BUSY) {      // wait for the previous STOP to finish
//			if(HAL_GetTick() - start > SMALL_TIMEOUT) {
//				return -1;
//			}
//		}
//	}
//
//	I2CSetACK(i2c, 1);
//	I2CSetPOS(i2c, 0);
//
//	i2c->CR1 |= I2C_CR1_START;
//	start = HAL_GetTick();
//	while(!(i2c->SR1 & I2C_SR1_SB)) {
//		if(HAL_GetTick() - start > SMALL_TIMEOUT) {
//			return -1;
//		}
//	}
//	return 0;
//}
//
//// Checks whether the specified address acks or not, and specifies whether a read or write frame is going out
//static int32_t I2CSendAddress(I2C_TypeDef *i2c, uint8_t address, uint8_t operation) {
//	i2c->DR = (address << 1) | operation;
//
//	uint32_t start = HAL_GetTick();
//	while(!(i2c->SR1 & I2C_SR1_ADDR)) {
//		if((i2c->SR1 & I2C_SR1_AF) || (HAL_GetTick() - start > SMALL_TIMEOUT)) {
//			// Clear AF: writing 0 clears it, writing 1 has no effect,
//			// so the inverted mask touches only AF.
//			i2c->SR1 = ~I2C_SR1_AF;
//			i2c->CR1 |= I2C_CR1_STOP;
//			return -1;
//		}
//	}
//
//	return 0;
//}
//
//static int32_t I2CSendPayload(I2C_TypeDef *i2c, uint8_t *payload, uint32_t len, uint8_t send_stop) {
//	if(len == 0) return -1;
//
//	for(uint32_t i = 0; i < len; i++) {
//
//		uint32_t start = HAL_GetTick();
//		while(!(i2c->SR1 & I2C_SR1_TXE)) {
//			if (HAL_GetTick() - start > SMALL_TIMEOUT) {
//				i2c->CR1 |= I2C_CR1_STOP;
//				return -1;
//			}
//		}
//
//		i2c->DR = payload[i];
//
//		start = HAL_GetTick();
//		while(!(i2c->SR1 & I2C_SR1_BTF)) {
//			if((i2c->SR1 & I2C_SR1_AF) || (HAL_GetTick() - start > SMALL_TIMEOUT)) {
//				// Clear AF: writing 0 clears it, writing 1 has no effect,
//				// so the inverted mask touches only AF.
//				i2c->SR1 = ~I2C_SR1_AF;
//				i2c->CR1 |= I2C_CR1_STOP;
//				return -1;
//			}
//		}
//	}
//
//	if(send_stop) i2c->CR1 |= I2C_CR1_STOP;
//
//	return 0;
//}
//
//
//static int32_t I2CRead(I2C_TypeDef *i2c, uint8_t *buffer, uint32_t len) {
//	if(len == 0) return -1;
//
//	uint32_t start = 0;
//	if(len == 1) {
//		I2CSetACK(i2c, 0);
//		I2CClearADDR(i2c);
//		i2c->CR1 |= I2C_CR1_STOP;
//
//		start = HAL_GetTick();
//		while(!(i2c->SR1 & I2C_SR1_RXNE)) {
//			if(HAL_GetTick() - start > SMALL_TIMEOUT) {
//				return -1;
//			}
//		}
//		buffer[0] = i2c->DR;
//	} else if(len == 2) {
//		I2CSetACK(i2c, 0);
//		I2CSetPOS(i2c, 1);
//		I2CClearADDR(i2c);
//
//		start = HAL_GetTick();
//		while(!(i2c->SR1 & I2C_SR1_BTF)) {
//			if(HAL_GetTick() - start > SMALL_TIMEOUT) {
//				i2c->CR1 |= I2C_CR1_STOP;
//				return -1;
//			}
//		}
//
//		i2c->CR1 |= I2C_CR1_STOP;
//		buffer[0] = i2c->DR;
//		buffer[1] = i2c->DR;
//	} else {
//		I2CClearADDR(i2c);
//
//		for(uint32_t i = 0; i < len - 3; i++) {
//			start = HAL_GetTick();
//			while(!(i2c->SR1 & I2C_SR1_RXNE)) {
//				if(HAL_GetTick() - start > SMALL_TIMEOUT) {
//					i2c->CR1 |= I2C_CR1_STOP;
//					return -1;
//				}
//			}
//			buffer[i] = i2c->DR;
//		}
//
//		start = HAL_GetTick();
//		while(!(i2c->SR1 & I2C_SR1_BTF)) {
//			if(HAL_GetTick() - start > SMALL_TIMEOUT) {
//				i2c->CR1 |= I2C_CR1_STOP;
//				return -1;
//			}
//		}
//
//		I2CSetACK(i2c, 0);
//		buffer[len - 3] = i2c->DR;
//
//		start = HAL_GetTick();
//		while(!(i2c->SR1 & I2C_SR1_BTF)) {
//			if(HAL_GetTick() - start > SMALL_TIMEOUT) {
//				i2c->CR1 |= I2C_CR1_STOP;
//				return -1;
//			}
//		}
//
//		i2c->CR1 |= I2C_CR1_STOP;
//
//		buffer[len - 2] = i2c->DR;
//		buffer[len - 1] = i2c->DR;
//	}
//	return 0;
//}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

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
  MX_I2C1_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
	  while(!button_pressed){
		  __WFI();
	  }
	  button_pressed = 0;

	  uint8_t cmd = 0x00;

	  cmd = 0x01;
	  if(I2CTransfer(I2C1, BH1750_ADDR, &cmd, 1, NULL, 0) != 0 || I2CWait(10) != 0) {
		  int32_t error_len = snprintf((char*)UART_BUFFER, sizeof(UART_BUFFER), "Error at Power On\r\n");
		  HAL_UART_Transmit(&huart1, (uint8_t*)UART_BUFFER, error_len, HAL_MAX_DELAY);
	  }

	  cmd = 0x07;
	  if(I2CTransfer(I2C1, BH1750_ADDR, &cmd, 1, NULL, 0) != 0 || I2CWait(10) != 0) {
		  int32_t error_len = snprintf((char*)UART_BUFFER, sizeof(UART_BUFFER), "Error at Reset\r\n");
		  HAL_UART_Transmit(&huart1, (uint8_t*)UART_BUFFER, error_len, HAL_MAX_DELAY);
	  }

	  cmd = 0x11;
	  if(I2CTransfer(I2C1, BH1750_ADDR, &cmd, 1, NULL, 0) != 0 || I2CWait(10) != 0) {
		  int32_t error_len = snprintf((char*)UART_BUFFER, sizeof(UART_BUFFER), "Error at setting it to HREST M2n\r\n");
		  HAL_UART_Transmit(&huart1, (uint8_t*)UART_BUFFER, error_len, HAL_MAX_DELAY);
	  }

	  uint8_t lux_buffer[2] = {0};
	  uint32_t check_at = 0;
	  uint32_t start = HAL_GetTick();
	  while(HAL_GetTick() - start < 60000) {
		  if(HAL_GetTick() - start >= check_at) {
			  if(i2c_bus.phase == I2C_IDLE && I2CTransfer(I2C1, BH1750_ADDR, NULL, 0, lux_buffer, 2) != 0) {
				  int32_t error_len = snprintf((char*)UART_BUFFER, sizeof(UART_BUFFER), "Error at read when HREST M2n\r\n");
				  HAL_UART_Transmit(&huart1, (uint8_t*)UART_BUFFER, error_len, HAL_MAX_DELAY);
			  }

			  if(i2c_bus.phase != I2C_RX && i2c_bus.phase != I2C_TX) {
				  uint16_t raw_lux = (lux_buffer[0] << 8) | lux_buffer[1];
				  uint32_t lux_x10 = (raw_lux * 25 + 3) / 6;
				  uint32_t lux_whole = lux_x10 / 10;
				  uint8_t lux_fraction = lux_x10 % 10;

				  int32_t len = snprintf((char*)UART_BUFFER, sizeof(UART_BUFFER), "Lux: %ld.%01d\r\n", lux_whole, lux_fraction);
				  HAL_UART_Transmit(&huart2, (uint8_t*)UART_BUFFER, len, HAL_MAX_DELAY);
			  }

			  check_at += 120;
		  }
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
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 96;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 2;
  RCC_OscInitStruct.PLL.PLLR = 2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 100000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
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

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin : PC13 */
  GPIO_InitStruct.Pin = GPIO_PIN_13;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI15_10_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin) {
	if(GPIO_Pin == GPIO_PIN_13) {
		button_pressed = 1;
	}
}

void I2C1_EV_IRQHandler(void) {
	I2CBus *bus = &i2c_bus;
	I2C_TypeDef *i2c = bus->i2c;

	switch(bus->phase){

	case I2C_START:
		if(i2c->SR1 & I2C_SR1_SB) {
			uint8_t read = (bus->tx_left == 0);
			bus->phase = I2C_ADDRESS;
			i2c->DR = (bus->address << 1) | read;
		}
		break;

	case I2C_ADDRESS:
		if(!(i2c->SR1 & I2C_SR1_ADDR)) break;

		if(bus->tx_left > 0) {
			bus->phase = I2C_TX;
			i2c->CR2 |= I2C_CR2_ITBUFEN; //needed for TXE interrupt
			I2CClearADDR(i2c);
		} else {
			bus->phase = I2C_RX;
			if(bus->rx_left == 1){
				I2CSetACK(i2c, 0);
				I2CClearADDR(i2c);
				i2c->CR2 |= I2C_CR2_ITBUFEN; //needed for RXNE interrupt
				i2c->CR1 |= I2C_CR1_STOP;
			} else if(bus->rx_left == 2) {
				I2CSetACK(i2c, 0);
				I2CSetPOS(i2c, 1);
				I2CClearADDR(i2c);
				// no need to enable ITBUFEN, as this branch depends on
				// BTF interrupt, which is already enabled due to ITEVTEN
			} else {
				I2CClearADDR(i2c);
				if(bus->rx_left > 3) i2c->CR2 |= I2C_CR2_ITBUFEN;
			}
		}
		break;

	case I2C_TX:
		if(bus->tx_left > 0) {
			if(i2c->SR1 & I2C_SR1_TXE) {
				i2c->DR = *bus->tx++;
				bus->tx_left--;
				//all bytes have been transferred, now we wait on BTF and TXE is no longer needed
				if(bus->tx_left == 0) i2c->CR2 &= ~I2C_CR2_ITBUFEN;
			}
		} else if(i2c->SR1 & I2C_SR1_BTF) {
			if(bus->rx_left > 0) {
				I2CSendStartIT(bus);
			} else {
				i2c->CR1 |= I2C_CR1_STOP;
				I2CFinish(bus, 0);
			}
		}
		break;

	case I2C_RX:
		if(bus->rx_left == 1) {
			if(i2c->SR1 & I2C_SR1_RXNE) {
				*bus->rx++ = i2c->DR;
				bus->rx_left = 0;
				I2CFinish(bus, 0);
			}
		} else if(bus->rx_left == 2) {
			if(i2c->SR1 & I2C_SR1_BTF) {
				i2c->CR1 |= I2C_CR1_STOP;
				*bus->rx++= i2c->DR;
				*bus->rx++= i2c->DR;
				bus->rx_left = 0;
				I2CFinish(bus, 0);
			}
		} else if(bus->rx_left == 3) {
			if(i2c->SR1 & I2C_SR1_BTF) {
				I2CSetACK(i2c, 0);
				*bus->rx++ = i2c->DR;
				bus->rx_left--;
			}
		} else if(i2c->SR1 & I2C_SR1_RXNE) {
			*bus->rx++ = i2c->DR;
			bus->rx_left--;
			if(bus->rx_left == 3) i2c->CR2 &= ~I2C_CR2_ITBUFEN;
		}
		break;

	default:
		break;
	}
}

void I2C1_ER_IRQHandler(void) {
	I2CBus *bus = &i2c_bus;
	I2C_TypeDef *i2c = bus->i2c;
	uint32_t sr1 = i2c->SR1;
	i2c->SR1 = ~(I2C_SR1_AF | I2C_SR1_BERR | I2C_SR1_ARLO | I2C_SR1_OVR);
	if(!(sr1 & I2C_SR1_ARLO)) i2c->CR1 |= I2C_CR1_STOP;
	I2CFinish(bus, -1);
}
/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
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
