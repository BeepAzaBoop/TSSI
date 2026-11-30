#ifndef TSSI_CAN_H
#define TSSI_CAN_H

#include "stm32f4xx_hal.h"
#include <stdbool.h>

HAL_StatusTypeDef TSSI_CAN_Init(void);
HAL_StatusTypeDef TSSI_CAN_Send(uint16_t id, uint8_t data[8]);
bool TSSI_CAN_Receive(void);
uint8_t TSSI_CAN_GetErrors(void);
#endif