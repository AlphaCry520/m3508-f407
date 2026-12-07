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
#include "can.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "can.h"
#include "motor_task.h"
#include "time_base.h"
#include "dji_motor.h"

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
static uint32_t t_can_last = 0;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/**
 * @brief 手写注册用的电机控制回调
 * @note  三角波：500 -> 1000（1s）-> 500（1s），周期 2s
 */
int16_t MyControl_Callback(struct dji_motor_object *motor)
{
  float control_current = 0;
  float time_reminder = 0;
  (void)motor;

  time_reminder = (float)(HAL_GetTick() % 2000) / 1000.0f;//两秒循环 + 三角波电流计算
  if (time_reminder <= 1.0f) control_current = 500.0f + 500.0f * time_reminder;
  else control_current = 1000.0f - 500.0f * (time_reminder - 1.0f);

  return (int16_t)control_current;
}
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
  MX_CAN1_Init();
  /* USER CODE BEGIN 2 */
  //配置时基
  time_base_init();

  //接受过滤器配置 32位掩码模式全通进FIFO 0
  CAN_FilterTypeDef can_filter0;
  can_filter0.FilterActivation = ENABLE;
  can_filter0.FilterBank = 0;
  can_filter0.FilterFIFOAssignment = CAN_FILTER_FIFO0;
  can_filter0.FilterIdHigh = 0x0000;
  can_filter0.FilterIdLow = 0x0000;
  can_filter0.FilterMaskIdHigh = 0x0000;
  can_filter0.FilterMaskIdLow = 0x0000;
  can_filter0.FilterMode = CAN_FILTERMODE_IDMASK;
  can_filter0.FilterScale = CAN_FILTERSCALE_32BIT;
  HAL_CAN_ConfigFilter(&hcan1, &can_filter0);

  //启动CAN1
  HAL_CAN_Start(&hcan1);
  //启动CAN1接收中断(接收到信息就触发的中断)
  HAL_CAN_ActivateNotification(&hcan1, CAN_IT_RX_FIFO0_MSG_PENDING);

  HAL_Delay(5000);//上电等待5秒（何意味等待）

  //注册一个M3508电机
  dji_motor_object_t dji_motor1_config = {0};
  dji_motor1_config.can = &hcan1;
  dji_motor1_config.control = MyControl_Callback;
  dji_motor1_config.motor_type = M3508;
  dji_motor1_config.rx_id = 0x201;//假设对应C620的ID为1
  if (dji_motor_register(&dji_motor1_config) == NULL)
  {
    Error_Handler();      /* 注册失败：类型不支持 / 池满 / 配置为空 */
  }

  /* 电调测试电流：500 ≈ 0.6A，C620 用大端序 */
  /*test_data[0] = (uint8_t)(500 >> 8);
  test_data[1] = (uint8_t)(500 & 0xFF);*/


  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    if (HAL_GetTick() - t_can_last >= 4u)
    {
      t_can_last = HAL_GetTick();
      dji_motor_control();
    }
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    /* 4ms 周期发送 0x200 电流报文；C620 超时会停机，必须持续发 */
    /*if ((HAL_GetTick() - t_can_last) >= 4U)
    {
      t_can_last = HAL_GetTick();
      motor_SendTastFrame();
    }*/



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
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 6;
  RCC_OscInitStruct.PLL.PLLN = 168;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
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

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan)
{
 if (hcan->Instance == CAN1)
 {
   uint8_t rx_data[8] = {0};
   CAN_RxHeaderTypeDef rx_header = {0};
   if (HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &rx_header, rx_data) != HAL_OK)
     return;

   //接收到标准数据帧 进行解析
   if (rx_header.IDE == CAN_ID_STD && rx_header.RTR == CAN_RTR_DATA)
   {
     dji_motor_rx_callback(hcan, rx_header.StdId, rx_data);//调用dji接收回调 接码对应实例的接收数据并存储在实例中
   }
 }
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
