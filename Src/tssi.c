#include "tssi.h"
#include "main.h"
#include "tssi_can.h"
#include "tssi_config.h"

#define HEARTBEAT_INTERVAL_MS 200U

static uint32_t lastHeartbeat = 0;
static uint8_t faultFlags = 0;
static uint8_t errorFlags = 0;
static uint8_t heartbeatCounter = 0;
#define FAULT_BUFFER_SIZE 16U

typedef struct {
  uint8_t flags;
  uint32_t timestamp;
} FaultEvent;

static volatile FaultEvent faultBuffer[FAULT_BUFFER_SIZE];
static volatile uint8_t faultHead = 0;
static volatile uint8_t faultTail = 0;
static volatile uint8_t faultOverflow = 0;
static IWDG_HandleTypeDef hiwdg;

static uint8_t TSSI_ReadFaults(void) {
  uint8_t flags = 0;

  if (HAL_GPIO_ReadPin(BMS_FAULT_PORT, BMS_FAULT_PIN) == BMS_FAULT_ACTIVE_STATE)
    flags |= TSSI_FAULT_BMS;

  if (HAL_GPIO_ReadPin(IMD_FAULT_PORT, IMD_FAULT_PIN) == IMD_FAULT_ACTIVE_STATE)
    flags |= TSSI_FAULT_IMD;

  return flags;
}

static void TSSI_UpdateFaults(void) { faultFlags = TSSI_ReadFaults(); }
static void TSSI_Watchdog_Init(void) {
  hiwdg.Instance = IWDG;
  hiwdg.Init.Prescaler = TSSI_IWDG_PRESCALER;
  hiwdg.Init.Reload = TSSI_IWDG_RELOAD;

  if (HAL_IWDG_Init(&hiwdg) != HAL_OK)
    Error_Handler();
}
static void TSSI_GPIO_Init(void) {
  BMS_FAULT_CLK_ENABLE();
  IMD_FAULT_CLK_ENABLE();

  GPIO_InitTypeDef gpio = {0};

  gpio.Mode = GPIO_MODE_IT_RISING_FALLING;

  gpio.Pin = BMS_FAULT_PIN;
  gpio.Pull = BMS_FAULT_PULL;
  HAL_GPIO_Init(BMS_FAULT_PORT, &gpio);

  gpio.Pin = IMD_FAULT_PIN;
  gpio.Pull = IMD_FAULT_PULL;
  HAL_GPIO_Init(IMD_FAULT_PORT, &gpio);
  HAL_NVIC_SetPriority(BMS_FAULT_IRQn, 1, 0);
  HAL_NVIC_SetPriority(IMD_FAULT_IRQn, 1, 0);

  HAL_NVIC_EnableIRQ(BMS_FAULT_IRQn);
  HAL_NVIC_EnableIRQ(IMD_FAULT_IRQn);
}
void TSSI_Init(void) {
  TSSI_Watchdog_Init();
  TSSI_GPIO_Init();

  if (TSSI_CAN_Init() != HAL_OK)
    Error_Handler();
  TSSI_UpdateFaults();
}
static void TSSI_SendFault(void) {
  if (faultOverflow)
    errorFlags |= TSSI_ERROR_FAULT_OVERFLOW;

  if (faultHead == faultTail)
    return;

  uint8_t flags = faultBuffer[faultTail].flags;
  uint32_t timestamp = faultBuffer[faultTail].timestamp;

  uint8_t data[8] = {flags,
                     errorFlags,
                     0,
                     0,
                     (uint8_t)timestamp,
                     (uint8_t)(timestamp >> 8),
                     (uint8_t)(timestamp >> 16),
                     (uint8_t)(timestamp >> 24)};

  if (TSSI_CAN_Send(TSSI_CAN_FAULT_ID, data) == HAL_OK) {
    faultTail = (faultTail + 1U) % FAULT_BUFFER_SIZE;
  } else {
    errorFlags |= TSSI_ERROR_CAN_TX;
    ;
  }
}

void TSSI_Poll(void) {
  errorFlags &= ~(TSSI_ERROR_CAN_WARNING | TSSI_ERROR_CAN_PASSIVE |
                  TSSI_ERROR_CAN_BUSOFF);

  errorFlags |= TSSI_CAN_GetErrors();

  TSSI_UpdateFaults();
  TSSI_SendFault();

  uint32_t now = HAL_GetTick();

  bool diagnosticRequest = TSSI_CAN_Receive();

  if (diagnosticRequest || now - lastHeartbeat >= HEARTBEAT_INTERVAL_MS) {
    if (now - lastHeartbeat >= HEARTBEAT_INTERVAL_MS) {
      lastHeartbeat = now;
    }

    uint8_t data[8] = {faultFlags,           errorFlags,
                       heartbeatCounter,     0,
                       (uint8_t)now,         (uint8_t)(now >> 8),
                       (uint8_t)(now >> 16), (uint8_t)(now >> 24)};

    if (TSSI_CAN_Send(TSSI_CAN_HEARTBEAT_ID, data) == HAL_OK) {
      heartbeatCounter = (heartbeatCounter + 1) % 9;
    } else {
      errorFlags |= TSSI_ERROR_CAN_TX;
      ;
    }
  }

  HAL_IWDG_Refresh(&hiwdg);
}
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin) {
  if (GPIO_Pin != BMS_FAULT_PIN && GPIO_Pin != IMD_FAULT_PIN)
    return;

  uint8_t next = (faultHead + 1U) % FAULT_BUFFER_SIZE;

  if (next == faultTail) {
    faultOverflow = 1;
    return;
  }

  faultBuffer[faultHead].flags = TSSI_ReadFaults();
  faultBuffer[faultHead].timestamp = HAL_GetTick();

  faultHead = next;
}