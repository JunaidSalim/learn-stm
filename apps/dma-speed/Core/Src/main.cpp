/*
  This program is used to compare speed between DMA m2m transfers and cortex cpu transfer. 
  Mastering stm book para 9.5.
*/

#include "main.h"
#include <stdio.h>
#include <string.h>

#define N 1000

UART_HandleTypeDef huart2;
DMA_HandleTypeDef hdma_m2m;

// const + initializer -> stored in flash. alignas(4) so WORD transfers start on a 4-byte boundary.
alignas(4) const uint8_t flashData[N] = {0xe7, 0x49, 0x9b, 0xdb, 0x30, 0x5a};  // rest are 0
alignas(4) uint8_t sramData[N];

static void GpioInit() {
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  GPIOInitStruct(GPIOA, GPIO_PIN_5, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL);  // LED = scope probe
  GPIOInitStruct(GPIOC, GPIO_PIN_13, GPIO_MODE_INPUT,
                 GPIO_NOPULL);  // blue button (low when pressed)
}

static void UartInit() {
  __HAL_RCC_USART2_CLK_ENABLE();
  GPIOInitStruct(GPIOA, GPIO_PIN_2, GPIO_MODE_AF_PP, GPIO_NOPULL,
                 3);                                                // TX (alt-function push-pull)
  GPIOInitStruct(GPIOA, GPIO_PIN_3, GPIO_MODE_INPUT, GPIO_NOPULL);  // RX

  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK) Error_Handler();
}

// Cortex-M3 cycle counter: counts every CPU clock (1 cycle = 1/72 us)
static void CycleCounterInit() {
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;  // turn on the debug/trace block
  DWT->CYCCNT = 0;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;  // start counting
}

static void Print(const char* text) {
  HAL_UART_Transmit(&huart2, (const uint8_t*)text, strlen(text), HAL_MAX_DELAY);
}

static void PrintResult(const char* name, uint32_t cycles) {
  char line[80];
  bool ok = memcmp(sramData, flashData, N) == 0;  // did the copy really work?
  uint32_t tenthsUs = cycles * 10 / (SystemCoreClock / 1000000);
  snprintf(line, sizeof(line), "%-22s %6lu cycles  %4lu.%lu us  %s\r\n", name,
           (unsigned long)cycles, (unsigned long)(tenthsUs / 10), (unsigned long)(tenthsUs % 10),
           ok ? "OK" : "WRONG");
  Print(line);
}

// One DMA M2M copy: itemSize = BYTE/HALFWORD/WORD, count = number of items
static uint32_t DmaCopy(uint32_t periphSize, uint32_t memSize, uint32_t count) {
  hdma_m2m.Instance = DMA1_Channel1;  // on F1 any DMA1 channel can do M2M
  hdma_m2m.Init.Direction = DMA_MEMORY_TO_MEMORY;
  hdma_m2m.Init.PeriphInc = DMA_PINC_ENABLE;  // source (flash) moves forward
  hdma_m2m.Init.MemInc = DMA_MINC_ENABLE;     // destination (SRAM) moves forward
  hdma_m2m.Init.PeriphDataAlignment = periphSize;
  hdma_m2m.Init.MemDataAlignment = memSize;
  hdma_m2m.Init.Mode = DMA_NORMAL;
  hdma_m2m.Init.Priority = DMA_PRIORITY_LOW;
  HAL_DMA_Init(&hdma_m2m);

  memset(sramData, 0, N);
  uint32_t start = DWT->CYCCNT;
  GPIOA->BSRR = GPIO_PIN_5;  // probe high (BSRR touches only this pin)
  HAL_DMA_Start(&hdma_m2m, (uint32_t)flashData, (uint32_t)sramData, count);
  HAL_DMA_PollForTransfer(&hdma_m2m, HAL_DMA_FULL_TRANSFER, HAL_MAX_DELAY);
  GPIOA->BRR = GPIO_PIN_5;  // probe low
  return DWT->CYCCNT - start;
}

static void RunTests() {
  uint32_t start;
  Print("\r\n--- Copy 1000 bytes flash -> SRAM ---\r\n");

  PrintResult("DMA byte (1000 x 1)", DmaCopy(DMA_PDATAALIGN_BYTE, DMA_MDATAALIGN_BYTE, N));
  PrintResult("DMA halfword (500 x 2)",
              DmaCopy(DMA_PDATAALIGN_HALFWORD, DMA_MDATAALIGN_HALFWORD, N / 2));
  PrintResult("DMA word (250 x 4)", DmaCopy(DMA_PDATAALIGN_WORD, DMA_MDATAALIGN_WORD, N / 4));

  memset(sramData, 0, N);
  start = DWT->CYCCNT;
  memcpy(sramData, flashData, N);
  PrintResult("memcpy", DWT->CYCCNT - start);

  memset(sramData, 0, N);
  start = DWT->CYCCNT;
  for (int i = 0; i < N; i++) sramData[i] = flashData[i];
  PrintResult("for loop (bytes)", DWT->CYCCNT - start);
}

int main(void) {
  HAL_Init();
  SystemClockInit();
  GpioInit();
  UartInit();
  __HAL_RCC_DMA1_CLK_ENABLE();
  CycleCounterInit();

  RunTests();
  while (1) {
    if (HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_13) == GPIO_PIN_RESET) {  // pressed
      RunTests();
      HAL_Delay(300);                                                  // simple debounce
      while (HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_13) == GPIO_PIN_RESET);  // wait for release
    }
  }
}
