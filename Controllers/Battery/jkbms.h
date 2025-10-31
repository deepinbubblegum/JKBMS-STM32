/*
 * jkbms.h
 *
 *  Created on: Oct 28, 2025
 *      Author: chaiwit
 */

#ifndef BATTERY_JKBMS_H_
#define BATTERY_JKBMS_H_

#include "main.h"
#include <stdio.h>

typedef struct JKBMS_t
{
    UART_HandleTypeDef *huart;
    void (*ReadAll)(struct JKBMS_t *JKBMS);
    void (*ReadTotalVoltage)(struct JKBMS_t *JKBMS);
} JKBMS_t;

void JKBMS_Init(JKBMS_t *JKBMS, UART_HandleTypeDef *huart);

#endif /* BATTERY_JKBMS_H_ */
