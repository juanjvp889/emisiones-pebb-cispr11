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
 * DUTY REAL DE PA7
 * ============================================================
 *
 * PA7 = TIM1_CH1N
 *
 * Queremos mantener aproximadamente:
 *
 * PA7 = 20 %
 *
 */
#define DUTY_PA7               20U


/*
 * ============================================================
 * FRECUENCIA CENTRAL
 * ============================================================
 *
 * TIM1 clock = 64 MHz
 *
 * Prescaler = 63
 *
 * 64 MHz / 64 = 1 MHz
 *
 * 1 tick = 1 us
 *
 *
 * Frecuencia central:
 *
 * f0 = 10 kHz
 *
 * T0 = 100 us
 *
 */
#define PWM_TICKS_NOMINAL      100U


/*
 * ============================================================
 * VARIACIÓN DEL PERIODO ±10 %
 * ============================================================
 *
 * T mínimo = 90 us
 *
 * f máximo = 11.11 kHz
 *
 *
 * T máximo = 110 us
 *
 * f mínimo = 9.09 kHz
 *
 */
#define PWM_TICKS_MIN           90U
#define PWM_TICKS_MAX          110U


/*
 * ============================================================
 * POSICIONES RLL
 * ============================================================
 *
 * El pulso de PA7 puede quedar:
 *
 * BEGIN -> al inicio del periodo
 *
 * END   -> al final del periodo
 *
 */
#define RLL_BEGIN               0U
#define RLL_END                 1U


/*
 * ============================================================
 * ACTIVAR / DESACTIVAR MÉTODO
 * ============================================================
 *
 * 1 = RCFRPPMFD + RLL
 *
 * 0 = PWM convencional a 10 kHz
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
 * DOS LFSR
 * ============================================================
 *
 * LFSR 1:
 *
 * cambia el periodo.
 *
 *
 * LFSR 2:
 *
 * decide BEGIN / END.
 *
 */

static uint32_t lfsr_period =
        0xABCDEU;


static uint32_t lfsr_position =
        0x54321U;


/*
 * ============================================================
 * VARIABLES DE DEBUG
 * ============================================================
 */

volatile uint32_t pwm_period_ticks =
        PWM_TICKS_NOMINAL;


volatile uint32_t pwm_ccr_ticks =
        80U;


volatile uint32_t rll_position =
        RLL_END;


/* USER CODE END PV */


/* Private function prototypes -----------------------------------------------*/

void SystemClock_Config(void);

static void MX_GPIO_Init(void);

static void MX_TIM1_Init(void);

static void MX_USART2_UART_Init(void);


/* USER CODE BEGIN PFP */

static uint32_t LFSR20_Next(
        uint32_t *state
);

static void TIM1_SetPWM1(void);

static void TIM1_SetPWM2(void);

static void SpreadSpectrum_RLL_Update(void);

/* USER CODE END PFP */


/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */


/**
  * @brief LFSR pseudoaleatorio de 20 bits
  */
static uint32_t LFSR20_Next(
        uint32_t *state
)
{

    uint32_t new_bit;


    /*
     * Realimentación:
     *
     * bits 19 y 16
     */

    new_bit =
        (
            ((*state) >> 19U)
            ^
            ((*state) >> 16U)
        )
        & 0x01U;


    /*
     * Desplazamiento
     */

    *state =
        (
            ((*state) << 1U)
            |
            new_bit
        )
        & 0xFFFFFU;


    /*
     * Un LFSR nunca debe
     * permanecer en cero.
     */

    if (*state == 0U)
    {
        *state = 0xABCDEU;
    }


    return *state;
}


/**
  * @brief Configurar CH1 en PWM1
  *
  * Con PA7 = CH1N:
  *
  * PWM1 permite colocar
  * el pulso de PA7 al FINAL.
  */
static void TIM1_SetPWM1(void)
{

    TIM1->CCMR1 =
        (
            TIM1->CCMR1
            &
            ~TIM_CCMR1_OC1M
        )
        |
        TIM_OCMODE_PWM1;

}


/**
  * @brief Configurar CH1 en PWM2
  *
  * Con PA7 = CH1N:
  *
  * PWM2 permite colocar
  * el pulso de PA7 al INICIO.
  */
static void TIM1_SetPWM2(void)
{

    TIM1->CCMR1 =
        (
            TIM1->CCMR1
            &
            ~TIM_CCMR1_OC1M
        )
        |
        TIM_OCMODE_PWM2;

}


/**
  * @brief Implementa RCFRPPMFD + RLL
  *
  * 1. Randomiza el periodo.
  *
  * 2. Mantiene duty de PA7 ≈ 20 %.
  *
  * 3. Randomiza la posición:
  *
  *    BEGIN
  *
  *    o
  *
  *    END
  *
  */
static void SpreadSpectrum_RLL_Update(void)
{

    uint32_t random_period;

    uint32_t random_position;

    uint32_t period_ticks;

    uint32_t pulse_ticks;

    uint32_t compare_ticks;

    uint32_t position;

    uint32_t primask;


#if SPREAD_ENABLE


    /*
     * ========================================================
     * RANDOM 1
     * ========================================================
     *
     * Escoger nuevo periodo.
     */

    random_period =
        LFSR20_Next(
            &lfsr_period
        );


    period_ticks =
        PWM_TICKS_MIN
        +
        (
            random_period
            %
            (
                PWM_TICKS_MAX
                -
                PWM_TICKS_MIN
                +
                1U
            )
        );


    /*
     * ========================================================
     * CALCULAR ANCHO REAL DEL PULSO DE PA7
     * ========================================================
     *
     * pulse = 20 % del periodo
     *
     */

    pulse_ticks =
        (
            (period_ticks * DUTY_PA7)
            +
            50U
        )
        /
        100U;


    if (pulse_ticks < 1U)
    {
        pulse_ticks = 1U;
    }


    /*
     * ========================================================
     * RANDOM 2
     * ========================================================
     *
     * Un bit decide:
     *
     * 0 -> BEGIN
     *
     * 1 -> END
     *
     */

    random_position =
        LFSR20_Next(
            &lfsr_position
        );


    position =
        random_position
        &
        0x01U;


    /*
     * ========================================================
     * CALCULAR CCR
     * ========================================================
     *
     * IMPORTANTE:
     *
     * PA7 = CH1N
     *
     *
     * BEGIN:
     *
     * usamos PWM2
     *
     * CCR = 20 % T
     *
     *
     * END:
     *
     * usamos PWM1
     *
     * CCR = 80 % T
     *
     */


    if (position == RLL_BEGIN)
    {

        /*
         * PA7:
         *
         * ████________________
         *
         */

        compare_ticks =
            pulse_ticks;

    }

    else
    {

        /*
         * PA7:
         *
         * ________________████
         *
         */

        compare_ticks =
            period_ticks
            -
            pulse_ticks;

    }


#else


    /*
     * ========================================================
     * PWM CONVENCIONAL
     * ========================================================
     *
     * 10 kHz
     *
     * PA7 ≈ 20 %
     *
     * Pulso al final.
     */

    period_ticks =
        PWM_TICKS_NOMINAL;


    pulse_ticks =
        (
            period_ticks
            *
            DUTY_PA7
        )
        /
        100U;


    compare_ticks =
        period_ticks
        -
        pulse_ticks;


    position =
        RLL_END;


#endif


    /*
     * ========================================================
     * PROTECCIONES
     * ========================================================
     */

    if (compare_ticks >= period_ticks)
    {
        compare_ticks =
            period_ticks - 1U;
    }


    if (compare_ticks < 1U)
    {
        compare_ticks = 1U;
    }


    /*
     * ========================================================
     * GUARDAR DEBUG
     * ========================================================
     */

    pwm_period_ticks =
        period_ticks;


    pwm_ccr_ticks =
        compare_ticks;


    rll_position =
        position;


    /*
     * ========================================================
     * ACTUALIZACIÓN DEL TIMER
     * ========================================================
     *
     * Se hace como un bloque corto para evitar
     * interrupciones entre ARR, CCR y modo PWM.
     *
     */

    primask =
        __get_PRIMASK();


    __disable_irq();


    /*
     * Nuevo periodo
     */

    TIM1->ARR =
        period_ticks - 1U;


    /*
     * Nuevo CCR
     */

    TIM1->CCR1 =
        compare_ticks;


    /*
     * Nueva posición
     */

    if (position == RLL_BEGIN)
    {

        /*
         * PA7 al inicio
         */

        TIM1_SetPWM2();

    }

    else
    {

        /*
         * PA7 al final
         */

        TIM1_SetPWM1();

    }


    /*
     * Restaurar estado de interrupciones
     */

    if (primask == 0U)
    {
        __enable_irq();
    }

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


  SystemClock_Config();


  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */


  MX_GPIO_Init();

  MX_TIM1_Init();

  MX_USART2_UART_Init();


  /* USER CODE BEGIN 2 */


  /*
   * =========================================================
   * CONDICIÓN INICIAL
   * =========================================================
   *
   * f = 10 kHz
   *
   * T = 100 us
   *
   * PA7 = 20 %
   *
   * inicialmente al FINAL.
   *
   */


  /*
   * PWM1:
   *
   * PA7 queda al final.
   */

  TIM1_SetPWM1();


  /*
   * ARR:
   *
   * 100 ticks
   *
   * ARR = 99
   */

  __HAL_TIM_SET_AUTORELOAD(
      &htim1,
      PWM_TICKS_NOMINAL - 1U
  );


  /*
   * PA7 = 20 %
   *
   * Como usamos PWM1:
   *
   * CCR = 80 %
   *
   */

  __HAL_TIM_SET_COMPARE(
      &htim1,
      TIM_CHANNEL_1,
      80U
  );


  /*
   * =========================================================
   * ARRANCAR PA8
   * =========================================================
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
   * ARRANCAR PA7
   * =========================================================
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
   * Limpiar bandera UPDATE.
   */

  __HAL_TIM_CLEAR_FLAG(
      &htim1,
      TIM_FLAG_UPDATE
  );


  /*
   * =========================================================
   * UART
   * =========================================================
   */

#if SPREAD_ENABLE


  uint8_t msg[] =

      "\r\n"
      "=================================\r\n"
      "RCFRPPMFD + RLL ACTIVO\r\n"
      "=================================\r\n"
      "Frecuencia central: 10 kHz\r\n"
      "Periodo aleatorio: 90 - 110 us\r\n"
      "Frecuencia aprox: 9.09 - 11.11 kHz\r\n"
      "Duty real PA7: aprox 20%\r\n"
      "Posicion PA7: BEGIN / END aleatoria\r\n"
      "\r\n";


#else


  uint8_t msg[] =

      "\r\n"
      "=================================\r\n"
      "PWM CONVENCIONAL\r\n"
      "=================================\r\n"
      "Frecuencia: 10 kHz\r\n"
      "Duty PA7: aprox 20%\r\n"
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
   * LOOP
   * =========================================================
   */

  /* USER CODE BEGIN WHILE */

  while (1)
  {

      /*
       * Esperar fin del periodo.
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
           * Limpiar bandera.
           */

          __HAL_TIM_CLEAR_FLAG(
              &htim1,
              TIM_FLAG_UPDATE
          );


          /*
           * Generar siguiente periodo
           * y siguiente posición.
           */

          SpreadSpectrum_RLL_Update();

      }

  }

  /* USER CODE END WHILE */


  /* USER CODE BEGIN 3 */

  /* USER CODE END 3 */

}


/**
  * @brief System Clock Configuration
  */

void SystemClock_Config(void)
{

  RCC_OscInitTypeDef RCC_OscInitStruct = {0};

  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};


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
  */

static void MX_TIM1_Init(void)
{

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};

  TIM_MasterConfigTypeDef sMasterConfig = {0};

  TIM_OC_InitTypeDef sConfigOC = {0};

  TIM_BreakDeadTimeConfigTypeDef sBreakDeadTimeConfig = {0};


  /*
   * =========================================================
   * TIMER
   * =========================================================
   */

  htim1.Instance =
      TIM1;


  /*
   * 64 MHz / 64
   *
   * = 1 MHz
   *
   * 1 tick = 1 us
   */

  htim1.Init.Prescaler =
      63;


  htim1.Init.CounterMode =
      TIM_COUNTERMODE_UP;


  /*
   * Inicio:
   *
   * 100 us
   *
   * 10 kHz
   */

  htim1.Init.Period =
      PWM_TICKS_NOMINAL - 1U;


  htim1.Init.ClockDivision =
      TIM_CLOCKDIVISION_DIV1;


  htim1.Init.RepetitionCounter =
      0;


  /*
   * IMPORTANTE:
   *
   * Para este método RLL estamos
   * actualizando ARR, CCR y PWM1/PWM2
   * juntos al inicio de cada periodo.
   *
   * Por eso no usamos preload aquí.
   */

  htim1.Init.AutoReloadPreload =
      TIM_AUTORELOAD_PRELOAD_DISABLE;


  if (
      HAL_TIM_Base_Init(
          &htim1
      )
      != HAL_OK
     )
  {
      Error_Handler();
  }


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
   * MASTER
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
   * CHANNEL 1
   * =========================================================
   *
   * Empezamos en PWM1.
   *
   */

  sConfigOC.OCMode =
      TIM_OCMODE_PWM1;


  sConfigOC.Pulse =
      80U;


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


  /*
   * =========================================================
   * DESACTIVAR CCR PRELOAD
   * =========================================================
   *
   * Queremos que CCR cambie junto
   * con ARR y el modo PWM.
   *
   */

  TIM1->CCMR1 &=
      ~TIM_CCMR1_OC1PE;


  /*
   * Pines:
   *
   * PA8 -> TIM1_CH1
   *
   * PA7 -> TIM1_CH1N
   */

  HAL_TIM_MspPostInit(
      &htim1
  );

}


/**
  * @brief USART2 Initialization Function
  */

static void MX_USART2_UART_Init(void)
{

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

}


/**
  * @brief GPIO Initialization Function
  */

static void MX_GPIO_Init(void)
{

  __HAL_RCC_GPIOA_CLK_ENABLE();

}


/* USER CODE BEGIN 4 */

/* USER CODE END 4 */


/**
  * @brief Error Handler
  */

void Error_Handler(void)
{

  __disable_irq();


  while (1)
  {
  }

}


#ifdef USE_FULL_ASSERT


void assert_failed(
    uint8_t *file,
    uint32_t line
)
{

}


#endif /* USE_FULL_ASSERT */