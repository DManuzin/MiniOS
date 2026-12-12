#include "applib.h"
#include "stm32f4xx_hal.h"
#include "MiniOS.h"


uint32_t HAL_GetTick()
{
	return os_now();
}

NORETURN void Error_Handler(void)
{
	__asm("bkpt #0");
	while(1) { }
}

//=====================  CubeMX generation HW  ==============================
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
  RCC_OscInitStruct.PLL.PLLM = 25;
  RCC_OscInitStruct.PLL.PLLN = 189;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK)
  {
    Error_Handler();
  }
}

//======================== Application =====================================
static void app_init()
{
	  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
	  HAL_Init();

	  /* Configure the system clock */
	  SystemClock_Config();

#ifdef USE_ASSERT
	//∆дем пару прерываний, в цел€х ловли граблей
	uint32_t start = HAL_GetTick();
	while ((int32_t)(HAL_GetTick() - start) < 2) { }
#endif
}

extern void test1_run();
extern void test2_run();
extern void test3_run();
extern void test4_run();
extern void test5_run();


int main(void)
{
	//ѕри инициализации оборудовани€ стартует генераци€ прерывани€ SysTick_Handler
	//ѕервые прерывани€ заваливают OS, так как система не готова их обработать (не стартовала)
	// онфигурировать SysTimer удобнее через HAL_Init(), таймер автоматически настроитс€ на 1ms

	app_init();
	test5_run();
	os_run(32);
}
