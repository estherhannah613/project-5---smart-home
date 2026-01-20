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
#include "spi.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

#include "FreeRTOS.h"
#include "task.h"

#include "string.h"
#include "stdio.h"
#include <stdint.h>
#include "stdbool.h"

#include"lcd.h"
#include"helpers.h"
#include "eeprom.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

//IR
#define NEC_START_MIN   12500u
#define NEC_START_MAX   14500u
#define NEC_ZERO_MAX    1700u   // <= this => '0' (near 1125us)
#define NEC_ONE_MIN     1701u   // >= this => '1' (near 2250us)
#define NEC_BITS        32u

//TIM
extern TIM_HandleTypeDef htim4;

//WIFI
#define WIFI_SSID "Testing"
#define WIFI_PASS "1234567812"
#define TALKBACK_ID "55191"
#define TALKBACK_API_KEY "YNMA8TNGE9M0OZ5W"
#define RX_BUFFER_SIZE 1024
uint8_t rx_buffer[RX_BUFFER_SIZE];
volatile uint16_t rx_index = 0;
volatile bool response_received = false;

// UART
extern UART_HandleTypeDef huart2;
extern UART_HandleTypeDef huart3;

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

//IR
volatile uint8_t irFrameReady = 0;
volatile uint32_t irData = 0;
volatile uint8_t irBitCount = 0;
typedef enum {
	STATE_OFF,        // system is off initially
	STATE_IDLE,       // waiting for Mode
	STATE_SELECT,     // after Mode pressed
	STATE_FAN,        // fan mode
	STATE_LIGHT       // light mode
} IR_State_t;
static IR_State_t irState = STATE_OFF;

//Status Check
int fan_speed = 0;
bool fan_is_on = false;
bool light_is_on = false;
uint32_t light_brightness = 0;
uint8_t MAIN_fan_is_on;
uint8_t MAIN_bulb_is_on;

//Keypad
char passkey[5] = { 0 };
char stored_password[5] = { 0 };

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

//Tasks
void vIRTask(void *pvParameters);
void vGpioSwitchTask(void *pvParameters);
void vBluetoothTask(void *pvParameters);
void vPasswordTask(void *pvParameters);
void StartThingSpeakTask(void *pvParameters);

//Helpers
char scan_keypad(void);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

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
	MX_TIM1_Init();
	MX_TIM3_Init();
	MX_TIM4_Init();
	MX_USART3_UART_Init();
	MX_SPI1_Init();
	MX_USART2_UART_Init();
	/* USER CODE BEGIN 2 */
	bulb_off();
	HAL_Delay(1000);

	LcdInit();
	lprint(0x80, "Welcome");
	const char *default_passwords[USER_COUNT] = { "1111", "2222", "3333",
			"4444", "5555" };

	for (uint8_t u = 0; u < USER_COUNT; u++) {
		eeprom_write_password(u, default_passwords[u]);
		HAL_Delay(10);
	}

	HAL_Delay(10);

	HAL_TIM_IC_Start_IT(&htim1, TIM_CHANNEL_2);
	HAL_TIM_PWM_Start(&htim4, TIM_CHANNEL_1);
	HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);

	HAL_UART_Receive_IT(&huart2, &rx_buffer[rx_index], 1);

	xTaskCreate(vPasswordTask, "password", 256, NULL, 1, NULL);
	vTaskStartScheduler();

	/* USER CODE END 2 */

	/* Infinite loop */
	/* USER CODE BEGIN WHILE */
	while (1) {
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

	/** Configure the main internal regulator output voltage
	 */
	__HAL_RCC_PWR_CLK_ENABLE();
	__HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

	/** Initializes the RCC Oscillators according to the specified parameters
	 * in the RCC_OscInitTypeDef structure.
	 */
	RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
	RCC_OscInitStruct.HSIState = RCC_HSI_ON;
	RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
	RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
	RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
	RCC_OscInitStruct.PLL.PLLM = 16;
	RCC_OscInitStruct.PLL.PLLN = 192;
	RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
	RCC_OscInitStruct.PLL.PLLQ = 4;
	if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
		Error_Handler();
	}

	/** Initializes the CPU, AHB and APB buses clocks
	 */
	RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
			| RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
	RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
	RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
	RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
	RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

	if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK) {
		Error_Handler();
	}
}

/* USER CODE BEGIN 4 */

//==============================HELPERS=====================================================================
void clear_rx_buffer(void) {
	HAL_UART_AbortReceive_IT(&huart2);
	memset(rx_buffer, 0, RX_BUFFER_SIZE);
	rx_index = 0;
	HAL_UART_Receive_IT(&huart2, &rx_buffer[0], 1);
}

bool esp_send_cmd(const char *cmd, const char *expected_response,
		uint32_t timeout) {
	clear_rx_buffer();
	HAL_UART_Transmit(&huart2, (uint8_t*) cmd, strlen(cmd), HAL_MAX_DELAY);

	uint32_t start_time = HAL_GetTick();
	while ((HAL_GetTick() - start_time) < timeout) {
		if (strstr((char*) rx_buffer, expected_response) != NULL) {
			return true;
		}
		vTaskDelay(pdMS_TO_TICKS(50));
	}
	return false; // Timeout
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
	if (huart->Instance == USART2) {
		if (rx_index < RX_BUFFER_SIZE - 1) {
			HAL_UART_Receive_IT(&huart2, &rx_buffer[rx_index + 1], 1);
			rx_index++;
		} else {
			clear_rx_buffer();
			HAL_UART_Receive_IT(&huart2, &rx_buffer[0], 1);
		}
	}
}

// --- ISR callback ---
void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim) {
	static uint32_t lastCapture = 0;

	if (htim->Instance == TIM1 && htim->Channel == HAL_TIM_ACTIVE_CHANNEL_2) {
		uint32_t now = HAL_TIM_ReadCapturedValue(htim, TIM_CHANNEL_2);
		uint32_t arr = htim->Instance->ARR;
		uint32_t diff =
				(now >= lastCapture) ?
						(now - lastCapture) : ((arr - lastCapture) + now);
		lastCapture = now;

		if (diff >= NEC_START_MIN && diff <= NEC_START_MAX) {
			// Detected start frame: reset decoder
			irData = 0;
			irBitCount = 0;
			return;
		}

		// If we're inside a frame, classify bits by edge-to-edge spacing
		if (irBitCount < NEC_BITS) {
			if (diff <= NEC_ZERO_MAX) {
				// bit '0' => shift in 0
				irData <<= 1;
				irBitCount++;
			} else if (diff >= NEC_ONE_MIN && diff < NEC_START_MIN) // prevent mis-read as next start
			{
				// bit '1' => shift in 1
				irData <<= 1;
				irData |= 1u;
				irBitCount++;
			}

			if (irBitCount == NEC_BITS) {
				irFrameReady = 1; // signal main/task to consume
			}
		}
	}
}

void fan_on(uint16_t duty) {
	// Direction: forward
	GPIOB->ODR |= (1 << 0);   // AIN1 = High
	GPIOB->ODR &= ~(1 << 1);   // AIN2 = Low

	// Enable PWM with requested duty cycle
	HAL_TIM_PWM_Start(&htim4, TIM_CHANNEL_1);
	__HAL_TIM_SET_COMPARE(&htim4, TIM_CHANNEL_1, duty);
}

void fan_off(void) {
	GPIOB->ODR &= ~((1 << 0) | (1 << 1));  // AIN1 = 0, AIN2 = 0
	HAL_TIM_PWM_Stop(&htim4, TIM_CHANNEL_1);
}

void light_on(uint32_t duty) {
	if (duty > 100)
		duty = 100; // clamp
	light_is_on = true;
	light_brightness = duty;
	__HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1,
			(duty * (__HAL_TIM_GET_AUTORELOAD(&htim3)+1)) / 100);
}

void light_off(void) {
	light_is_on = false;
	__HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, 0);
}
uint8_t isSwitchPressed(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin) {
	// If button is active LOW (pressed = 0)
	if (HAL_GPIO_ReadPin(GPIOx, GPIO_Pin) == GPIO_PIN_RESET) {
		HAL_Delay(20); // debounce
		if (HAL_GPIO_ReadPin(GPIOx, GPIO_Pin) == GPIO_PIN_RESET) {
			return 1; // pressed
		}
	}
	return 0; // not pressed
}

void uart3_print(const char *str) {
	//  HAL_UART_Transmit(&huart2, (uint8_t*)str, strlen(str), HAL_MAX_DELAY);
	HAL_UART_Transmit(&huart3, (uint8_t*) str, strlen(str), HAL_MAX_DELAY);
}

//===================================================================================================================
//================================TASKS=============================================================================

void StartThingSpeakTask(void *pvParameters) {
	vTaskDelay(pdMS_TO_TICKS(10000)); // Wait 10 seconds
	if (!esp_send_cmd("ATE0\r\n", "OK", 3000)) {
		vTaskSuspend(NULL); // Suspend task, fundamental error
	}
	vTaskDelay(pdMS_TO_TICKS(500));
	if (!esp_send_cmd("AT\r\n", "OK", 3000)) {
		vTaskSuspend(NULL); // Suspend task, fundamental error

	}
	vTaskDelay(pdMS_TO_TICKS(500));
	char http_get_request[256];
	char cipsend_cmd[32];

	for (;;) {

		if (!esp_send_cmd("AT+PING=\"8.8.8.8\"\r\n", "OK", 5000)) {
			vTaskDelay(pdMS_TO_TICKS(10000));
			continue;
		}
		esp_send_cmd("AT+CIPSTART=\"TCP\",\"api.thingspeak.com\",80\r\n", "OK",
				7000);

		if (strstr((char*) rx_buffer, "CONNECT") != NULL
				|| strstr((char*) rx_buffer, "ALREADY CONNECTED") != NULL
				|| strstr((char*) rx_buffer, "OK") != NULL) {
			vTaskDelay(pdMS_TO_TICKS(500));

			sprintf(http_get_request,
					"GET /talkbacks/%s/commands/execute?api_key=%s\r\nHost: api.thingspeak.com\r\n\r\n",
					TALKBACK_ID, TALKBACK_API_KEY);
			sprintf(cipsend_cmd, "AT+CIPSEND=%d\r\n", strlen(http_get_request));

			if (esp_send_cmd(cipsend_cmd, ">", 3000)) {

				if (esp_send_cmd(http_get_request, "SEND OK", 10000)) {
					if (strstr((char*) rx_buffer, "LED_OFF") != NULL) {
						HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_SET);
						MAIN_bulb_is_on = 0;
					} else if (strstr((char*) rx_buffer, "LED_ON") != NULL) {
						HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_RESET);
						MAIN_bulb_is_on = 1;
					} else if (strstr((char*) rx_buffer, "FAN_ON") != NULL) {
						fan_on(100);
						MAIN_fan_is_on = 1;
					} else if (strstr((char*) rx_buffer, "FAN_OFF") != NULL) {
						fan_off();
						MAIN_fan_is_on = 0;
					}
				}
			}
			esp_send_cmd("AT+CIPCLOSE\r\n", "OK", 2000);
		} else {
			esp_send_cmd("AT+CIPCLOSE\r\n", "OK", 2000);
		}
		vTaskDelay(pdMS_TO_TICKS(20000));
	}
}

void vIRTask(void *pvParameters) {
	LcdFxn(0, 0x01);
	lprint(0x80, "Power OFF");

	for (;;) {
		if (irFrameReady) {
			uint32_t code = irData;
			irFrameReady = 0;

			switch (irState) {
			case STATE_OFF:
				if (code == 0x01FE48B7) {
					LcdFxn(0, 0x01);
					lprint(0x80, "Power ON");
					vTaskDelay(pdMS_TO_TICKS(1000));
					irState = STATE_IDLE;
				}
				break;

			case STATE_IDLE:
				if (code == 0x01FE58A7) {
					irState = STATE_SELECT;
					LcdFxn(0, 0x01);
					lprint(0x80, "Select Mode:");
				}
				break;

			case STATE_SELECT:
				if (code == 0x01FE30CF) { // Button 4
					irState = STATE_FAN;
					LcdFxn(0, 0x01);
					lprint(0x80, "Select Mode:");
					lprint(0xC0, "Fan");
				} else if (code == 0x01FEB04F) { // Button 5
					irState = STATE_LIGHT;
					LcdFxn(0, 0x01);
					lprint(0x80, "Select Mode:");
					lprint(0xC0, "Light");
				}
				break;

			case STATE_FAN:
				LcdFxn(0, 0x01);
				lprint(0x80, "Fan mode:");

				if (code == 0x01FE807F) {  // Play/Pause button
					if (fan_is_on) {
						// Pause fan
						fan_is_on = false;
						fan_off();
						lprint(0xC0, "pause");
						MAIN_fan_is_on = 0;
					} else {
						fan_is_on = true;
						if (fan_speed == 0)
							fan_speed = 100;
						fan_on(fan_speed);
						lprint(0xC0, "play");
						MAIN_fan_is_on = 1;
					}
				} else if (code == 0x01FE50AF) {   // Speed 1
					fan_speed = 30;
					fan_is_on = true;
					fan_on(fan_speed);
					lprint(0xC0, "play - 30%");
					MAIN_fan_is_on = 1;
				} else if (code == 0x01FED827) {   // Speed 2
					fan_speed = 50;
					fan_is_on = true;
					fan_on(fan_speed);
					lprint(0xC0, "play - 50%");
					MAIN_fan_is_on = 1;
				} else if (code == 0x01FEF807) {   // Speed 3
					fan_speed = 80;
					fan_is_on = true;
					fan_on(fan_speed);
					lprint(0xC0, "play - 80%");
					MAIN_fan_is_on = 1;
				} else if (code == 0x01FE708F) {   // Exit
					LcdFxn(0, 0x01);
					lprint(0x80, "Exiting fan mode");
					HAL_Delay(1000);
					irState = STATE_SELECT;
					LcdFxn(0, 0x01);
					lprint(0x80, "Select Mode:");
				}
				break;

			case STATE_LIGHT:
				LcdFxn(0, 0x01);
				lprint(0x80, "Light mode:");

				if (code == 0x01FE807F) {  // Play/Pause
					if (light_is_on) {
						light_off();
						lprint(0xC0, "pause");
						light_is_on = 0;
					} else {
						if (light_brightness == 0)
							light_brightness = 100;
						light_on(light_brightness);
						lprint(0xC0, "play");
						light_is_on = 1;
					}
				} else if (code == 0x01FE50AF) {   // Bright 1
					light_on(10);
					lprint(0xC0, "30% bright");
					light_is_on = 1;
				} else if (code == 0x01FED827) {   // Bright 2
					light_on(40);
					lprint(0xC0, "50% bright");
					light_is_on = 1;
				} else if (code == 0x01FEF807) {   // Bright 3
					light_on(100);
					lprint(0xC0, "80% Bright");
					light_is_on = 1;
				} else if (code == 0x01FE708F) {   // Exit
					LcdFxn(0, 0x01);
					lprint(0x80, "Exiting light");
					HAL_Delay(1000);
					irState = STATE_SELECT;
					LcdFxn(0, 0x01);
					lprint(0x80, "Select Mode:");
				}
				break;

			}
		}

		vTaskDelay(pdMS_TO_TICKS(10));
	}
}

void vGpioSwitchTask(void *pvParameters) {
	while (1) {
		// Check PB7 -> FAN toggle
		if (isSwitchPressed(GPIOB, GPIO_PIN_7)) {
			if (MAIN_fan_is_on) {
				// Turn OFF
				MAIN_fan_is_on = 0;
				fan_off();
				LcdFxn(0, 0x01);
				lprint(0x80, "Fan OFF-gpio sw");
			} else {
				// Turn ON
				MAIN_fan_is_on = 1;
				fan_on(100);
				LcdFxn(0, 0x01);
				lprint(0x80, "Fan ON-gpio sw");
			}

			vTaskDelay(pdMS_TO_TICKS(300)); // debounce + wait until release
		}

		// Check PB3 -> BULB toggle
		if (isSwitchPressed(GPIOB, GPIO_PIN_3)) {
			if (MAIN_bulb_is_on) {
				// Turn OFF
				MAIN_bulb_is_on = 0;
				bulb_off();
				LcdFxn(0, 0x01);
				lprint(0x80, "Bulb OFF-gpio sw");
			} else {
				// Turn ON
				MAIN_bulb_is_on = 1;
				bulb_on();
				LcdFxn(0, 0x01);
				lprint(0x80, "Bulb ON-gpio sw");
			}

			vTaskDelay(pdMS_TO_TICKS(300)); // debounce + wait until release
		}

		vTaskDelay(pdMS_TO_TICKS(50)); // periodic polling
	}
}

void vBluetoothTask(void *pvParameters) {
	char ch;
	while (1) {
		if (HAL_UART_Receive(&huart3, (uint8_t*) &ch, 1, 10) == HAL_OK) {
			switch (ch) {
			case '1':
				fan_on(100);
				LcdFxn(0, 0x01);
				lprint(0x80, "Fan ON-BT"); // first line
				uart3_print("Fan ON");
				MAIN_fan_is_on = 1;
				break;

			case '2':
				fan_off();
				LcdFxn(0, 0x01);
				lprint(0x80, "Fan OFF-BT");
				uart3_print("Fan OFF");
				MAIN_fan_is_on = 0;
				break;

			case '3':
				bulb_on();
				LcdFxn(0, 0x01);
				lprint(0x80, "Bulb ON-BT");
				uart3_print("Bulb ON");
				MAIN_bulb_is_on = 1;
				break;

			case '4':
				bulb_off();
				LcdFxn(0, 0x01);
				lprint(0x80, "Bulb OFF-BT");
				uart3_print("Bulb OFF");
				MAIN_bulb_is_on = 0;
				break;

			default:
				// unknown char, do nothing extra
				break;
			}
		}

		vTaskDelay(pdMS_TO_TICKS(20));
	}
}

void vPasswordTask(void *pvParameters) {

	while (1) {
		char key = scan_keypad();
		if (key == '*') {
			// --- Select user ---
			SELECT_USER: LcdFxn(0, 0x01);
			lprint(0x80, "Select User 1-5");

			int user = -1;
			while (user == -1) {
				key = scan_keypad();
				if (key >= '1' && key <= '5') {
					user = key - '1';   // 0..4
					LcdFxn(0, 0x01);
					lprint(0x80, "User ");
					char buf[2] = { key, '\0' };
					lprint(0xC0, buf);
					HAL_Delay(1000);
				}
			}

			// --- Enter password ---
			ENTER_PASSWORD: LcdFxn(0, 0x01);
			char buff[32];
			sprintf(buff, "Passkey for %d:", user + 1);
			lprint(0x80, buff);
			memset(passkey, 0, sizeof(passkey));
			int i = 0;

			while (1) {
				key = scan_keypad();
				if (key) {
					if (key == '#') {
						passkey[i] = '\0';
						eeprom_read_password(user, stored_password);

						if (strcmp(passkey, stored_password) == 0) {
							LcdFxn(0, 0x01);
							lprint(0x80, "Access Granted");
							GPIOC->ODR |= (1 << 10);
							HAL_Delay(1000);
							GPIOC->ODR &= ~(1 << 10);

							// --- User Menu ---
							LcdFxn(0, 0x01);
							lprint(0x80, "A:Change passkey");
							lprint(0xC0, "B:Enter C:Logout");

							char action = 0;
							while (!action) {
								key = scan_keypad();
								if (key == 'A') {
									// --- Change passkey ---

									while (scan_keypad())
										;
									HAL_Delay(200);

									LcdFxn(0, 0x01);
									lprint(0x80, "New passkey:");
									memset(passkey, 0, sizeof(passkey));
									i = 0;

									while (1) {
										key = scan_keypad();
										if (key) {
											if (key == '#') {
												passkey[i] = '\0';
												eeprom_write_password(user,
														passkey);

												LcdFxn(0, 0x01);
												char buf[32];
												sprintf(buf, "Passkey for %d",
														user + 1);
												lprint(0x80, buf);
												lprint(0xC0, "updated!");
												HAL_Delay(1000);

												// Go back to Enter Passkey
												goto ENTER_PASSWORD;
											}
											if (i < PASSWORD_LENGTH) {
												passkey[i++] = key;
												lprint(0xC0 + i - 1, "*");
											}
											while (scan_keypad())
												;
											HAL_Delay(300);
										}
									}
								} else if (key == 'B') {
									// --- Enter into system ---
									LcdFxn(0, 0x01);
									lprint(0x80, "Entry in System");
									HAL_Delay(1000);
									xTaskCreate(vGpioSwitchTask, "gpioSwitch",
											256, NULL, 1, NULL);
									xTaskCreate(vBluetoothTask, "bluetooth",
											256, NULL, 1, NULL);
									xTaskCreate(vIRTask, "ir", 256, NULL, 1,
									NULL);
									xTaskCreate(StartThingSpeakTask,
											"thingSpeakTask", 2048,
											NULL, 1,
											NULL);
									break; // back to main loop
								} else if (key == 'C') {
									// --- Logout ---
									LcdFxn(0, 0x01);
									lprint(0x80, "Logged Out");
									HAL_Delay(1000);
									goto SELECT_USER;
									// restart user selection
								}
							}
							break; // exit to main loop
						} else {
							LcdFxn(0, 0x01);
							lprint(0x80, "Wrong Password");
							lprint(0xC0, "Access denied!");
							GPIOC->ODR |= (1 << 2);
							HAL_Delay(1000);
							GPIOC->ODR &= ~(1 << 2);
							goto ENTER_PASSWORD;
							// retry same user
						}
					}

					if (i < PASSWORD_LENGTH) {
						passkey[i++] = key;
						lprint(0xC0 + i - 1, "*");
					}
					while (scan_keypad())
						;
					HAL_Delay(300);
				}
			}
		}
	}
}
/* USER CODE END 4 */

/**
 * @brief  Period elapsed callback in non blocking mode
 * @note   This function is called  when TIM2 interrupt took place, inside
 * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
 * a global variable "uwTick" used as application time base.
 * @param  htim : TIM handle
 * @retval None
 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim) {
	/* USER CODE BEGIN Callback 0 */

	/* USER CODE END Callback 0 */
	if (htim->Instance == TIM2) {
		HAL_IncTick();
	}
	/* USER CODE BEGIN Callback 1 */

	/* USER CODE END Callback 1 */
}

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

#ifdef  USE_FULL_ASSERT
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
