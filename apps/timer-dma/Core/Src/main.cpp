/*
  Timer + DMA LED blink (STM32F103RB, Nucleo-F103RB)

  TIM2 overflows every 0.1 s. Each overflow sends a DMA request (TIM2_UP -> DMA1 Channel 2),
  and the DMA copies the next word of ledPattern[] into GPIOA->BSRR:
    word 0: set   PA5 -> LED on
    word 1: reset PA5 -> LED off
  Circular mode repeats this forever. No interrupts, no callbacks: the CPU does nothing.

  PA5: LED (LD2)
*/

#include "main.h"

TIM_HandleTypeDef htim2;
DMA_HandleTypeDef hdma_tim2_up;

// Global (not a local in main): the DMA keeps reading it forever.
// BSRR: bits 0-15 set pins high, bits 16-31 set pins low; other pins are untouched.
uint32_t ledPattern[] = {GPIO_PIN_5, GPIO_PIN_5 << 16};

static void GpioInit() {
  __HAL_RCC_GPIOA_CLK_ENABLE();
  GPIOInitStruct(GPIOA, GPIO_PIN_5, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL);  // LED (PA5 = LD2)
}

static void TimerInit() {
  __HAL_RCC_TIM2_CLK_ENABLE();
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 7199;  // 72 MHz / 7200 = 10 kHz
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 999;  // 10 kHz / 1000 = 10 Hz = 0.1 s
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK) Error_Handler();
}

static void DmaInit() {
  __HAL_RCC_DMA1_CLK_ENABLE();
  hdma_tim2_up.Instance = DMA1_Channel2;  // TIM2_UP is wired to DMA1 channel 2 on STM32F1
  hdma_tim2_up.Init.Direction = DMA_MEMORY_TO_PERIPH;  // ledPattern[] -> GPIOA->BSRR
  hdma_tim2_up.Init.PeriphInc = DMA_PINC_DISABLE;       // always the same register
  hdma_tim2_up.Init.MemInc = DMA_MINC_ENABLE;           // ledPattern[0], [1], [0], ...
  hdma_tim2_up.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;  // BSRR is 32-bit
  hdma_tim2_up.Init.MemDataAlignment = DMA_MDATAALIGN_WORD;     // uint32_t array
  hdma_tim2_up.Init.Mode = DMA_CIRCULAR;                        // restart after the last word
  hdma_tim2_up.Init.Priority = DMA_PRIORITY_LOW;
  if (HAL_DMA_Init(&hdma_tim2_up) != HAL_OK) Error_Handler();
}

int main(void) {
  HAL_Init();
  SystemClockInit();

  GpioInit();
  TimerInit();
  DmaInit();

  if (HAL_DMA_Start(&hdma_tim2_up, (uint32_t)ledPattern, (uint32_t)&GPIOA->BSRR, 2) != HAL_OK)
    Error_Handler();

  __HAL_TIM_ENABLE_DMA(&htim2, TIM_DMA_UPDATE);

  HAL_TIM_Base_Start(&htim2);

  while (1);  // the CPU is free: the timer and the DMA blink the LED on their own
}
