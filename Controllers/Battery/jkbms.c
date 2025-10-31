/*
 * jkbms.c
 *
 *  Created on: Oct 28, 2025
 *      Author: chaiwit
 */

#include "Battery/jkbms.h"

// funtion prototype
void JKBMS_Init(JKBMS_t *JKBMS, UART_HandleTypeDef *huart);
void ReadAll(JKBMS_t *JKBMS);
void ReadTotalVoltage(JKBMS_t *JKBMS);

void JKBMS_Init(JKBMS_t *JKBMS, UART_HandleTypeDef *huart)
{
    printf("JKBMS Init\n");
    JKBMS->huart = huart;
    JKBMS->ReadAll = ReadAll;
    JKBMS->ReadTotalVoltage = ReadTotalVoltage;
}

void ReadAll(JKBMS_t *JKBMS)
{
    // uint8_t data[] = {
    //     0x4E, 0x57, 0x00, 0x13, 0x00, 0x00, 0x00, 0x00,
    //     0x06, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    //     0x68, 0x00, 0x00, 0x01, 0x29};
    // uint16_t data_size = sizeof(data);

    // if (HAL_UART_Transmit(JKBMS->huart, data, data_size, HAL_MAX_DELAY) != HAL_OK)
    // {
    //     printf("UART Transmit Error\n");
    //     return;
    // }

    // recive
    uint8_t buff[100] = {0};
    HAL_StatusTypeDef status;
    status = HAL_UART_Receive(JKBMS->huart, buff, sizeof(buff), HAL_MAX_DELAY);
    if (status != HAL_OK)
    {
        printf("UART Receive Error\n");
        return;
    }

    printf("Recv Body: ");
    for (int i = 0; i < sizeof(buff); i++)
    {
        printf("%02X ", buff[i]);
    }
    printf("\n");
}

void ReadTotalVoltage(JKBMS_t *JKBMS)
{
    printf("JKBMS ReadTotalVoltage\n");
    // Command frame to read TOTAL VOLTAGE (ID 0x83)
    uint8_t data[] = {
        0x4E, 0x57, 0x00, 0x13, 0x00, 0x00, 0x00, 0x00, // Header and ID
        0x03, // <--- CHANGED: Command Word (0x03 = Read instructions)
        0x03, // Frame Source (0x03 = PC)
        0x00, // Transport Type (0x00 = Read data)
        0x83, // <--- CHANGED: Data Identification Code (0x83 = Total battery voltage)
        0x00, 0x00, 0x00, 0x00, // Record number (can be 0)
        0x68, // End ID
        0x00, 0x00, 0x01, 0xA9  // Checksum (pre-calculated sum of bytes 0-16)
    };
    uint16_t data_size = sizeof(data);

    // --- Transmit ---
    if (HAL_UART_Transmit(JKBMS->huart, data, data_size, 100) != HAL_OK) // 100ms timeout
    {
        printf("UART Transmit Error\n");
        return;
    }

    // --- Receive ---
    // The response for a single value is much smaller. A 64-byte buffer is enough.
    uint8_t buff[64] = {0}; // <--- CHANGED: Smaller buffer
    HAL_StatusTypeDef status;
    
    // Use a specific timeout (e.g., 500ms) instead of HAL_MAX_DELAY
    status = HAL_UART_Receive(JKBMS->huart, buff, sizeof(buff), 500); // <--- CHANGED: Timeout

    if (status != HAL_OK)
    {
        if (status == HAL_TIMEOUT)
        {
            // This is common if the BMS response is shorter than sizeof(buff)
            // We can still process the data received.
            printf("UART Receive Timeout (Partial data likely received)\n");
        }
        else
        {
            printf("UART Receive Error: %d\n", status);
            return;
        }
    }

    // Check if the response is valid and is for Total Voltage
    if (buff[0] == 0x4E && buff[1] == 0x57 && buff[11] == 0x83)
    {
        // Combine High Byte and Low Byte
        // (buff[12] << 8) shifts the high byte 8 bits to the left
        // | buff[13] adds the low byte
        uint16_t raw_voltage = (buff[12] << 8) | buff[13];
        
        // Convert to Voltage
        // From doc (ID 0x83): Unit is 0.01V (10mV) 
        float voltage = raw_voltage * 0.01f; 
        
        printf("JKBMS Total Voltage: %.2f V\n", voltage);
    }
    else
    {
        printf("Invalid JKBMS response received.\n");
    }
}