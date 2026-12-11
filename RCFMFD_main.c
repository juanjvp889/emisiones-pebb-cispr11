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
#include <stdio.h>


/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */


/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */


/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */


/*
 * ============================================================
 * DUTY
 * ============================================================
 *
 * CH1  (PA8)  ≈ 80 %
 * CH1N (PA7)  ≈ 20 % complementario
 *
 */
#define DUTY_TEST              80U


/*
 * ============================================================
 * CONFIGURACIÓN DEL TIMER
 * ============================================================
 *
 * TIM1 clock = 64 MHz
 * Prescaler = 63
 *
 * 64 MHz / (63 + 1) = 1 MHz
 *
 * 1 tick = 1 us
 *
 */


/*
 * ============================================================
 * FRECUENCIA NOMINAL
 * ============================================================
 *
 * f0 = 10 kHz
 *
 * T0 = 1 / 10000
 *
 * T0 = 100 us
 *
 */
#define PWM_TICKS_NOMINAL      100U


/*
 * ============================================================
 * RANGO SPREAD SPECTRUM
 * ============================================================
 *
 * Variación del periodo = ±10 %
 *
 * T mínimo:
 *
 * 90 us
 *
 * f máximo:
 *
 * 1 / 90 us = 11.11 kHz
 *
 *
 * T máximo:
 *
 * 110 us
 *
 * f mínimo:
 *
 * 1 / 110 us = 9.09 kHz
 *
 *
 * Rango aproximado:
 *
 * 9.09 kHz - 11.11 kHz
 *
 */
#define PWM_TICKS_MIN           90U
#define PWM_TICKS_MAX          110U


/*
 * ============================================================
 * ACTIVAR / DESACTIVAR SPREAD SPECTRUM
 * ============================================================
 *
 * 1 = RCFMFD activo
 *
 * 0 = PWM convencional fijo a 10 kHz
 *
 */
#define SPREAD_ENABLE           1U


/* USER CODE END PD */


/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */


/* Private variables ---------------------------------------------------------*/

TIM_HandleTypeDef htim1;

UART_HandleTypeDef huart2;


/* USER CODE BEGIN PV */


/*
 * ============================================================
 * LFSR DE 20 BITS
 * ============================================================
 *
 * Generador pseudoaleatorio.
 *
 * Nunca debe inicializarse en 0.
 *
 */
static uint32_t lfsr20 = 0xABCDEU;


/*
 * Variables para observar desde debugger.
 *
 * pwm_period_ticks:
 *
 * Debe variar entre 90 y 110.
 *
 *
 * pwm_ccr_ticks:
 *
 * Cambia proporcionalmente para mantener
 * constante el duty de CH1.
 *
 */
volatile uint32_t pwm_period_ticks =
        PWM_TICKS_NOMINAL;


volatile uint32_t pwm_ccr_ticks =
        (PWM_TICKS_NOMINAL * DUTY_TEST) / 100U;


/* USER CODE END PV */


/* Private function prototypes -----------------------------------------------*/

void SystemClock_Config(void);

static void MX_GPIO_Init(void);

static void MX_TIM1_Init(void);

static void MX_USART2_UART_Init(void);


/* USER CODE BEGIN PFP */

static uint32_t LFSR20_Next(void);

static void SpreadSpectrum_Update(void);

/* USER CODE END PFP */


/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */


/**
  * @brief Generador pseudoaleatorio LFSR de 20 bits
  *
  * @retval Nuevo número pseudoaleatorio
  */
static uint32_t LFSR20_Next(void)
{

    uint32_t new_bit;


    /*
     * Realimentación utilizando
     * los bits 19 y 16
     */
    new_bit =
        ((lfsr20 >> 19U) ^
         (lfsr20 >> 16U))
        & 0x01U;


    /*
     * Desplazar registro
     * una posición
     */
    lfsr20 =
        ((lfsr20 << 1U) | new_bit)
        & 0xFFFFFU;


    /*
     * El estado 0 no es válido
     * para un LFSR
     */
    if (lfsr20 == 0U)
    {
        lfsr20 = 0xABCDEU;
    }


    return lfsr20;
}


/**
  * @brief Actualiza ARR y CCR para implementar RCFMFD
  *
  * El periodo cambia aleatoriamente entre
  * 90 y 110 us.
  *
  * El CCR cambia en la misma proporción
  * para mantener constante el duty.
  *
  */
static void SpreadSpectrum_Update(void)
{

    uint32_t random_value;

    uint32_t period_ticks;

    uint32_t compare_ticks;


#if SPREAD_ENABLE


    /*
     * ========================================================
     * OBTENER NÚMERO PSEUDOALEATORIO
     * ========================================================
     */

    random_value = LFSR20_Next();


    /*
     * ========================================================
     * GENERAR NUEVO PERIODO
     * ========================================================
     *
     * Periodo:
     *
     * 90 ... 110 ticks
     *
     * Como:
     *
     * 1 tick = 1 us
     *
     * tenemos:
     *
     * 90 ... 110 us
     *
     */

    period_ticks =
        PWM_TICKS_MIN
        +
        (
            random_value
            %
            (
                PWM_TICKS_MAX
                -
                PWM_TICKS_MIN
                +
                1U
            )
        );


#else


    /*
     * ========================================================
     * PWM CONVENCIONAL
     * ========================================================
     *
     * Periodo fijo:
     *
     * 100 us
     *
     * 10 kHz
     *
     */

    period_ticks =
        PWM_TICKS_NOMINAL;


#endif


    /*
     * ========================================================
     * RECALCULAR CCR
     * ========================================================
     *
     * CCR = Duty * Periodo
     *
     *
     * Ejemplo nominal:
     *
     * T = 100 us
     *
     * CCR =
     *
     * 100 * 0.80
     *
     * CCR = 80
     *
     *
     * Si:
     *
     * T = 110 us
     *
     * CCR = 88
     *
     *
     * 88 / 110 = 0.80
     *
     *
     * De esta forma CH1 permanece
     * aproximadamente en 80 %
     *
     * y CH1N aproximadamente en 20 %.
     *
     */

    compare_ticks =
        (
            (period_ticks * DUTY_TEST)
            +
            50U
        )
        /
        100U;


    /*
     * Protección.
     *
     * CCR nunca debe ser mayor
     * o igual al periodo.
     */
    if (compare_ticks >= period_ticks)
    {
        compare_ticks =
            period_ticks - 1U;
    }


    /*
     * ========================================================
     * GUARDAR PARA DEBUG
     * ========================================================
     */

    pwm_period_ticks =
        period_ticks;


    pwm_ccr_ticks =
        compare_ticks;


    /*
     * ========================================================
     * ACTUALIZAR ARR
     * ========================================================
     *
     * Periodo = ARR + 1
     *
     */

    __HAL_TIM_SET_AUTORELOAD(
        &htim1,
        period_ticks - 1U
    );


    /*
     * ========================================================
     * ACTUALIZAR CCR
     * ========================================================
     *
     * Mantiene constante
     * el duty de CH1.
     *
     */

    __HAL_TIM_SET_COMPARE(
        &htim1,
        TIM_CHANNEL_1,
        compare_ticks
    );

}


/* USER CODE END 0 */


/**
  * @brief The application entry point.
  * @retval int
  */

int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */


  /*
   * =========================================================
   * MCU CONFIGURATION
   * =========================================================
   */

  HAL_Init();


  /* USER CODE BEGIN Init */

  /* USER CODE END Init */


  /*
   * Configure the system clock
   */

  SystemClock_Config();


  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */


  /*
   * Initialize all configured peripherals
   */

  MX_GPIO_Init();

  MX_TIM1_Init();

  MX_USART2_UART_Init();


  /* USER CODE BEGIN 2 */


  /*
   * =========================================================
   * PWM INICIAL
   * =========================================================
   *
   * ARR inicial:
   *
   * 100 ticks
   *
   * T = 100 us
   *
   * f = 10 kHz
   *
   */

  __HAL_TIM_SET_AUTORELOAD(
      &htim1,
      PWM_TICKS_NOMINAL - 1U
  );


  /*
   * =========================================================
   * CCR INICIAL
   * =========================================================
   *
   * 80 % de 100:
   *
   * CCR = 80
   *
   */

  __HAL_TIM_SET_COMPARE(
      &htim1,
      TIM_CHANNEL_1,
      (PWM_TICKS_NOMINAL * DUTY_TEST) / 100U
  );


  /*
   * =========================================================
   * ARRANCAR PWM PRINCIPAL
   * =========================================================
   *
   * PA8
   *
   * TIM1_CH1
   *
   * Duty ≈ 80 %
   *
   */

  if (
      HAL_TIM_PWM_Start(
          &htim1,
          TIM_CHANNEL_1
      )
      != HAL_OK
     )
  {
      Error_Handler();
  }


  /*
   * =========================================================
   * ARRANCAR PWM COMPLEMENTARIO
   * =========================================================
   *
   * PA7
   *
   * TIM1_CH1N
   *
   * Duty ≈ 20 %
   *
   * El dead-time configurado
   * se mantiene activo.
   *
   */

  if (
      HAL_TIMEx_PWMN_Start(
          &htim1,
          TIM_CHANNEL_1
      )
      != HAL_OK
     )
  {
      Error_Handler();
  }


  /*
   * Limpiar bandera UPDATE
   * antes de comenzar.
   */

  __HAL_TIM_CLEAR_FLAG(
      &htim1,
      TIM_FLAG_UPDATE
  );


  /*
   * =========================================================
   * MENSAJE UART
   * =========================================================
   */

#if SPREAD_ENABLE


  uint8_t msg[] =

      "\r\n"
      "============================\r\n"
      "RCFMFD ACTIVO\r\n"
      "============================\r\n"
      "Frecuencia central: 10 kHz\r\n"
      "Frecuencia aprox: 9.09 - 11.11 kHz\r\n"
      "Periodo: 90 - 110 us\r\n"
      "Duty CH1: 80%\r\n"
      "Duty CH1N: aprox 20%\r\n"
      "Salida complementaria CH1N activa\r\n"
      "\r\n";


#else


  uint8_t msg[] =

      "\r\n"
      "============================\r\n"
      "PWM CONVENCIONAL\r\n"
      "============================\r\n"
      "Frecuencia: 10 kHz\r\n"
      "Periodo: 100 us\r\n"
      "Duty CH1: 80%\r\n"
      "Duty CH1N: aprox 20%\r\n"
      "\r\n";


#endif


  HAL_UART_Transmit(
      &huart2,
      msg,
      sizeof(msg) - 1U,
      100
  );


  /* USER CODE END 2 */


  /*
   * =========================================================
   * INFINITE LOOP
   * =========================================================
   */

  /* USER CODE BEGIN WHILE */

  while (1)
  {

      /*
       * Esperar a que termine
       * un periodo PWM.
       */

      if (
          __HAL_TIM_GET_FLAG(
              &htim1,
              TIM_FLAG_UPDATE
          )
          != RESET
         )
      {

          /*
           * Limpiar bandera UPDATE.
           */

          __HAL_TIM_CLEAR_FLAG(
              &htim1,
              TIM_FLAG_UPDATE
          );


          /*
           * Calcular ARR y CCR
           * para el siguiente periodo.
           */

          SpreadSpectrum_Update();

      }

  }

  /* USER CODE END WHILE */


  /* USER CODE BEGIN 3 */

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

  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};


  /*
   * =========================================================
   * OSCILLATOR
   * =========================================================
   */

  RCC_OscInitStruct.OscillatorType =
      RCC_OSCILLATORTYPE_HSI;


  RCC_OscInitStruct.HSIState =
      RCC_HSI_ON;


  RCC_OscInitStruct.HSICalibrationValue =
      RCC_HSICALIBRATION_DEFAULT;


  RCC_OscInitStruct.PLL.PLLState =
      RCC_PLL_ON;


  RCC_OscInitStruct.PLL.PLLSource =
      RCC_PLLSOURCE_HSI;


  RCC_OscInitStruct.PLL.PLLMUL =
      RCC_PLL_MUL16;


  if (
      HAL_RCC_OscConfig(
          &RCC_OscInitStruct
      )
      != HAL_OK
     )
  {
      Error_Handler();
  }


  /*
   * =========================================================
   * CLOCK CONFIGURATION
   * =========================================================
   */

  RCC_ClkInitStruct.ClockType =

      RCC_CLOCKTYPE_HCLK
      |
      RCC_CLOCKTYPE_SYSCLK
      |
      RCC_CLOCKTYPE_PCLK1
      |
      RCC_CLOCKTYPE_PCLK2;


  RCC_ClkInitStruct.SYSCLKSource =
      RCC_SYSCLKSOURCE_PLLCLK;


  RCC_ClkInitStruct.AHBCLKDivider =
      RCC_SYSCLK_DIV1;


  RCC_ClkInitStruct.APB1CLKDivider =
      RCC_HCLK_DIV2;


  RCC_ClkInitStruct.APB2CLKDivider =
      RCC_HCLK_DIV1;


  if (
      HAL_RCC_ClockConfig(
          &RCC_ClkInitStruct,
          FLASH_LATENCY_2
      )
      != HAL_OK
     )
  {
      Error_Handler();
  }


  /*
   * =========================================================
   * TIM1 CLOCK
   * =========================================================
   */

  PeriphClkInit.PeriphClockSelection =
      RCC_PERIPHCLK_TIM1;


  PeriphClkInit.Tim1ClockSelection =
      RCC_TIM1CLK_HCLK;


  if (
      HAL_RCCEx_PeriphCLKConfig(
          &PeriphClkInit
      )
      != HAL_OK
     )
  {
      Error_Handler();
  }

}


/**
  * @brief TIM1 Initialization Function
  * @param None
  * @retval None
  */

static void MX_TIM1_Init(void)
{

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};

  TIM_MasterConfigTypeDef sMasterConfig = {0};

  TIM_OC_InitTypeDef sConfigOC = {0};

  TIM_BreakDeadTimeConfigTypeDef sBreakDeadTimeConfig = {0};


  /* USER CODE BEGIN TIM1_Init 0 */

  /* USER CODE END TIM1_Init 0 */


  /* USER CODE BEGIN TIM1_Init 1 */

  /* USER CODE END TIM1_Init 1 */


  /*
   * =========================================================
   * TIM1
   * =========================================================
   *
   * Timer clock = 64 MHz
   *
   * Prescaler = 63
   *
   * 64 MHz / 64 = 1 MHz
   *
   * 1 tick = 1 us
   *
   */

  htim1.Instance =
      TIM1;


  htim1.Init.Prescaler =
      63;


  htim1.Init.CounterMode =
      TIM_COUNTERMODE_UP;


  /*
   * Inicialmente:
   *
   * ARR = 99
   *
   * ARR + 1 = 100
   *
   * T = 100 us
   *
   * f = 10 kHz
   *
   */

  htim1.Init.Period =
      PWM_TICKS_NOMINAL - 1U;


  htim1.Init.ClockDivision =
      TIM_CLOCKDIVISION_DIV1;


  htim1.Init.RepetitionCounter =
      0;


  /*
   * =========================================================
   * ARR PRELOAD
   * =========================================================
   *
   * Los cambios de ARR se cargan
   * en el evento UPDATE siguiente.
   *
   */

  htim1.Init.AutoReloadPreload =
      TIM_AUTORELOAD_PRELOAD_ENABLE;


  if (
      HAL_TIM_Base_Init(
          &htim1
      )
      != HAL_OK
     )
  {
      Error_Handler();
  }


  /*
   * Clock interno
   */

  sClockSourceConfig.ClockSource =
      TIM_CLOCKSOURCE_INTERNAL;


  if (
      HAL_TIM_ConfigClockSource(
          &htim1,
          &sClockSourceConfig
      )
      != HAL_OK
     )
  {
      Error_Handler();
  }


  /*
   * PWM
   */

  if (
      HAL_TIM_PWM_Init(
          &htim1
      )
      != HAL_OK
     )
  {
      Error_Handler();
  }


  /*
   * =========================================================
   * MASTER CONFIG
   * =========================================================
   */

  sMasterConfig.MasterOutputTrigger =
      TIM_TRGO_RESET;


  sMasterConfig.MasterOutputTrigger2 =
      TIM_TRGO2_RESET;


  sMasterConfig.MasterSlaveMode =
      TIM_MASTERSLAVEMODE_DISABLE;


  if (
      HAL_TIMEx_MasterConfigSynchronization(
          &htim1,
          &sMasterConfig
      )
      != HAL_OK
     )
  {
      Error_Handler();
  }


  /*
   * =========================================================
   * PWM CHANNEL 1
   * =========================================================
   */

  sConfigOC.OCMode =
      TIM_OCMODE_PWM1;


  sConfigOC.Pulse =
      0;


  sConfigOC.OCPolarity =
      TIM_OCPOLARITY_HIGH;


  sConfigOC.OCNPolarity =
      TIM_OCNPOLARITY_HIGH;


  sConfigOC.OCFastMode =
      TIM_OCFAST_DISABLE;


  sConfigOC.OCIdleState =
      TIM_OCIDLESTATE_RESET;


  sConfigOC.OCNIdleState =
      TIM_OCNIDLESTATE_RESET;


  if (
      HAL_TIM_PWM_ConfigChannel(
          &htim1,
          &sConfigOC,
          TIM_CHANNEL_1
      )
      != HAL_OK
     )
  {
      Error_Handler();
  }


  /*
   * =========================================================
   * DEAD TIME
   * =========================================================
   */

  sBreakDeadTimeConfig.OffStateRunMode =
      TIM_OSSR_DISABLE;


  sBreakDeadTimeConfig.OffStateIDLEMode =
      TIM_OSSI_DISABLE;


  sBreakDeadTimeConfig.LockLevel =
      TIM_LOCKLEVEL_OFF;


  sBreakDeadTimeConfig.DeadTime =
      64;


  sBreakDeadTimeConfig.BreakState =
      TIM_BREAK_DISABLE;


  sBreakDeadTimeConfig.BreakPolarity =
      TIM_BREAKPOLARITY_HIGH;


  sBreakDeadTimeConfig.BreakFilter =
      0;


  sBreakDeadTimeConfig.Break2State =
      TIM_BREAK2_DISABLE;


  sBreakDeadTimeConfig.Break2Polarity =
      TIM_BREAK2POLARITY_HIGH;


  sBreakDeadTimeConfig.Break2Filter =
      0;


  sBreakDeadTimeConfig.AutomaticOutput =
      TIM_AUTOMATICOUTPUT_ENABLE;


  if (
      HAL_TIMEx_ConfigBreakDeadTime(
          &htim1,
          &sBreakDeadTimeConfig
      )
      != HAL_OK
     )
  {
      Error_Handler();
  }


  /* USER CODE BEGIN TIM1_Init 2 */


  /*
   * =========================================================
   * CCR1 PRELOAD
   * =========================================================
   *
   * ARR y CCR cambian sincronizados
   * en los eventos UPDATE.
   *
   */

  TIM1->CCMR1 |=
      TIM_CCMR1_OC1PE;


  /* USER CODE END TIM1_Init 2 */


  /*
   * Configurar pines:
   *
   * PA8 -> TIM1_CH1
   *
   * PA7 -> TIM1_CH1N
   *
   */

  HAL_TIM_MspPostInit(
      &htim1
  );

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


  huart2.Instance =
      USART2;


  huart2.Init.BaudRate =
      115200;


  huart2.Init.WordLength =
      UART_WORDLENGTH_8B;


  huart2.Init.StopBits =
      UART_STOPBITS_1;


  huart2.Init.Parity =
      UART_PARITY_NONE;


  huart2.Init.Mode =
      UART_MODE_TX_RX;


  huart2.Init.HwFlowCtl =
      UART_HWCONTROL_NONE;


  huart2.Init.OverSampling =
      UART_OVERSAMPLING_16;


  huart2.Init.OneBitSampling =
      UART_ONE_BIT_SAMPLE_DISABLE;


  huart2.AdvancedInit.AdvFeatureInit =
      UART_ADVFEATURE_NO_INIT;


  if (
      HAL_UART_Init(
          &huart2
      )
      != HAL_OK
     )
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

  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */


  /*
   * GPIO Ports Clock Enable
   */

  __HAL_RCC_GPIOA_CLK_ENABLE();


  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */

}


/* USER CODE BEGIN 4 */

/* USER CODE END 4 */


/**
  * @brief This function is executed in case of error occurrence.
  * @retval None
  */

void Error_Handler(void)
{

  /* USER CODE BEGIN Error_Handler_Debug */


  __disable_irq();


  while (1)
  {
  }


  /* USER CODE END Error_Handler_Debug */

}


#ifdef USE_FULL_ASSERT


/**
  * @brief Reports the name of the source file
  * and the source line number where the
  * assert_param error has occurred.
  */

void assert_failed(
    uint8_t *file,
    uint32_t line
)
{

  /* USER CODE BEGIN 6 */

  /* USER CODE END 6 */

}


#endif /* USE_FULL_ASSERT */