#include "tssi_can.h"
#include "stm32f4xx_hal_can.h"
#include "tssi_config.h"

static CAN_HandleTypeDef hcan1;

HAL_StatusTypeDef TSSI_CAN_Init(void) {
  __HAL_RCC_CAN1_CLK_ENABLE();

  hcan1.Instance = CAN1;
  hcan1.Init.Prescaler = 6;
  hcan1.Init.Mode = CAN_MODE_SILENT_LOOPBACK;
  hcan1.Init.SyncJumpWidth = CAN_SJW_1TQ;
  hcan1.Init.TimeSeg1 = CAN_BS1_11TQ;
  hcan1.Init.TimeSeg2 = CAN_BS2_2TQ;
  hcan1.Init.AutoBusOff = ENABLE;
  hcan1.Init.AutoRetransmission = ENABLE;

  if (HAL_CAN_Init(&hcan1) != HAL_OK)
    return HAL_ERROR;

  CAN_FilterTypeDef filter = {0};

  filter.FilterBank = 0;
  filter.FilterMode = CAN_FILTERMODE_IDMASK;
  filter.FilterScale = CAN_FILTERSCALE_32BIT;

  filter.FilterIdHigh = TSSI_CAN_REQUEST_ID << 5;
  filter.FilterIdLow = 0x0000U;

  filter.FilterMaskIdHigh = 0xFFE0U;
  filter.FilterMaskIdLow = 0x0006U;

  filter.FilterFIFOAssignment = CAN_RX_FIFO0;
  filter.FilterActivation = ENABLE;
  filter.SlaveStartFilterBank = 14;

  if (HAL_CAN_ConfigFilter(&hcan1, &filter) != HAL_OK)
    return HAL_ERROR;

  return HAL_CAN_Start(&hcan1);
}
HAL_StatusTypeDef TSSI_CAN_Send(uint16_t id, uint8_t data[8]) {
  CAN_TxHeaderTypeDef header = {0};
  uint32_t mailbox;
  header.StdId = id;
  header.IDE = CAN_ID_STD;
  header.RTR = CAN_RTR_DATA;
  header.DLC = 8;

  return HAL_CAN_AddTxMessage(&hcan1, &header, data, &mailbox);
}

CAN_RxHeaderTypeDef rxHeader;
uint8_t rxData[8];

bool TSSI_CAN_Receive(void) {
  if (HAL_CAN_GetRxFifoFillLevel(&hcan1, CAN_RX_FIFO0) == 0)
    return false;

  if (HAL_CAN_GetRxMessage(&hcan1, CAN_RX_FIFO0, &rxHeader, rxData) != HAL_OK)
    return false;

  return rxHeader.IDE == CAN_ID_STD && rxHeader.StdId == TSSI_CAN_REQUEST_ID &&
         rxHeader.RTR == CAN_RTR_DATA && rxHeader.DLC == 0;
}
uint8_t TSSI_CAN_GetErrors(void) {
  uint8_t errors = 0;
  uint32_t status = hcan1.Instance->ESR;

  if (status & CAN_ESR_EWGF)
    errors |= TSSI_ERROR_CAN_WARNING;

  if (status & CAN_ESR_EPVF)
    errors |= TSSI_ERROR_CAN_PASSIVE;

  if (status & CAN_ESR_BOFF)
    errors |= TSSI_ERROR_CAN_BUSOFF;

  return errors;
}