/*
  STM32F103RBT6
  Flash: 128 KB
  RAM:   20  KB

  A0:   ADC1 CH0
  A1:   ADC1 CH1 @ DMA1 CH1   (Up   strip reading)
  A2:   ADC1 CH2 @ DMA1 CH1   (Left strip reading)
  A3:   FM17580 RST
  A4:   SPI1 CS (Used by FM17580)
  A5:   LED

*/

#include "main.h"
#include <string.h>

using Integer = uint8_t;

UART_HandleTypeDef huart2;
DMA_HandleTypeDef hdma_usart2_tx;
DMA_HandleTypeDef hdma_usart2_rx;

char msg[] = "Hello! Testing DMA using HAL functions! Type 1 character:\r\n";
Integer rxData[1];
Integer echo[1];

volatile bool txDone = false;
volatile bool rxDone = false;

static void GpioInit() {
  __HAL_RCC_GPIOA_CLK_ENABLE();
  GPIOInitStruct(GPIOA, GPIO_PIN_5, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL);  // LED
}

static void UartInit() {
  __HAL_RCC_USART2_CLK_ENABLE();
  GPIOInitStruct(GPIOA, GPIO_PIN_2, GPIO_MODE_AF_PP, GPIO_NOPULL, 3);  // TX
  GPIOInitStruct(GPIOA, GPIO_PIN_3, GPIO_MODE_INPUT, GPIO_NOPULL);     // RX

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

static void DmaChannelInit(DMA_HandleTypeDef* hdma, DMA_Channel_TypeDef* channel,
                           uint32_t direction) {
  hdma->Instance = channel;
  hdma->Init.Direction = direction;
  hdma->Init.PeriphInc = DMA_PINC_DISABLE;
  hdma->Init.MemInc = DMA_MINC_ENABLE;
  hdma->Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
  hdma->Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
  hdma->Init.Mode = DMA_NORMAL;
  hdma->Init.Priority = DMA_PRIORITY_LOW;
  if (HAL_DMA_Init(hdma) != HAL_OK) Error_Handler();
}

static void DmaInit() {
  __HAL_RCC_DMA1_CLK_ENABLE();

  DmaChannelInit(&hdma_usart2_tx, DMA1_Channel7, DMA_MEMORY_TO_PERIPH);  // USART2_TX
  DmaChannelInit(&hdma_usart2_rx, DMA1_Channel6, DMA_PERIPH_TO_MEMORY);  // USART2_RX

  __HAL_LINKDMA(&huart2, hdmatx, hdma_usart2_tx);
  __HAL_LINKDMA(&huart2, hdmarx, hdma_usart2_rx);

  HAL_NVIC_SetPriority(DMA1_Channel7_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Channel7_IRQn);
  HAL_NVIC_SetPriority(DMA1_Channel6_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Channel6_IRQn);
  HAL_NVIC_SetPriority(USART2_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(USART2_IRQn);
}

// Called by the HAL when the last byte has left the UART
void HAL_UART_TxCpltCallback(UART_HandleTypeDef* huart) {
  if (huart->Instance == USART2) {
    txDone = true;
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);  // LED on
  }
}

// Called by the HAL when all 3 bytes are in rxData
void HAL_UART_RxCpltCallback(UART_HandleTypeDef* huart) {
  if (huart->Instance == USART2) rxDone = true;
}

// Called by the HAL on a UART error; it has stopped reception, so restart it
void HAL_UART_ErrorCallback(UART_HandleTypeDef* huart) {
  if (huart->Instance == USART2) HAL_UART_Receive_DMA(&huart2, rxData, sizeof(rxData));
}

int main(void) {
  HAL_Init();
  SystemClockInit();
  GpioInit();
  UartInit();
  DmaInit();

  HAL_UART_Receive_DMA(&huart2, rxData, sizeof(rxData));
  HAL_UART_Transmit_DMA(&huart2, (uint8_t*)msg, strlen(msg));

  while (1) {
    if (rxDone && txDone) {
      rxDone = false;
      txDone = false;
      memcpy(echo, rxData, sizeof(echo));                     // save before receiving again
      HAL_UART_Receive_DMA(&huart2, rxData, sizeof(rxData));  // wait for the next 3 bytes
      HAL_UART_Transmit_DMA(&huart2, echo, sizeof(echo));     // send these 3 back
    }
  }
}