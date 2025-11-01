/*
 * jkbms.h
 *
 *  Created on: Oct 28, 2025
 *      Author: chaiwit
 */

#ifndef BATTERY_JKBMS_H_
#define BATTERY_JKBMS_H_

#include "main.h" // สำหรับ HAL Types (UART_HandleTypeDef)
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

/**
 * @brief ระบุเวอร์ชันของโปรโตคอล JK BMS
 */
typedef enum
{
    BMS_V0 = 0,
    BMS_V1 = 1
} bms_type;

/**
 * @brief ข้อมูลแรงดันของเซลล์แต่ละเซลล์
 */
struct jk_bms_cell_voltage
{
    uint8_t cell_number;
    uint16_t cell_voltage; // หน่วย mV
};

/**
 * @brief ข้อมูลการตั้งค่าขีดจำกัดของแบตเตอรี่
 */
struct jk_bms_limits
{
    uint16_t battery_charge_voltage;          // หน่วย 0.01V
    uint16_t battery_charge_current_limit;    // หน่วย 1.0A
    uint16_t battery_discharge_current_limit; // หน่วย 1.0A
    uint16_t battery_discharge_voltage;       // หน่วย 0.01V
};

/**
 * @brief สถานะการแจ้งเตือน (Alarms)
 */
struct jk_bms_alarms
{
    uint16_t alarm_data; // ค่าดิบ 16-bit
    bool low_capacity;
    bool power_tube_overtemperature;
    bool charging_overvoltage;
    bool discharging_undervoltage;
    bool battery_over_temperature;
    bool charging_overcurrent;
    bool discharging_overcurrent;
    bool cell_pressure_difference;
    bool overtemperature_alarm_battery_box;
    bool battery_low_temperature;
    bool cell_overvoltage;
    bool cell_undervoltage;
    bool a_protection_309_1;
    bool a_protection_309_2;
};

/**
 * @brief สถานะปัจจุบันของแบตเตอรี่
 */
struct jk_bms_battery_status
{
    int8_t power_tube_temperature; // หน่วย °C
    int8_t sensor_temperature_1;   // หน่วย °C
    int8_t sensor_temperature_2;   // หน่วย °C
    int8_t temperature_sensor_count;
    uint16_t battery_voltage; // V0: 0.01V, V1: 0.01V
    int16_t battery_current;  // V0: 0.01A, V1: 0.1A (ค่าบวก=ชาร์จ, ค่าลบ=ดิสชาร์จ)
    uint8_t battery_soc;      // หน่วย %
    uint16_t battery_cycles;
    uint32_t battery_cycle_capacity; // V0 only

    // V0 specific (สำหรับ Debug)
    uint8_t current_low_byte;
    uint8_t current_hi_byte;
};

/**
 * @brief Struct หลักสำหรับรวบรวมข้อมูล BMS ทั้งหมด
 */
struct jk_bms_battery_info
{
    uint8_t cells_number;
    struct jk_bms_cell_voltage cells_voltage[24]; // รองรับสูงสุด 24 เซลล์
    struct jk_bms_battery_status battery_status;
    struct jk_bms_alarms battery_alarms;
    struct jk_bms_limits battery_limits;
};

/**
 * @brief ส่งคำสั่งร้องขอข้อมูลสถานะ (Status Frame) ไปยัง BMS
 * @param huart Pointer ไปยัง UART handle ของคุณ (เช่น &huart1)
 * @param type เวอร์ชันโปรโตคอล (BMS_V0 หรือ BMS_V1)
 */
void JK_BMS_RequestStatus(UART_HandleTypeDef *huart, bms_type type);

/**
 * @brief ตรวจสอบความถูกต้องของ Frame ที่ได้รับ (Checksum/Terminator)
 * @param data Pointer ไปยังจุดเริ่มต้นของ Frame ที่ได้รับ
 * @param frame_size ขนาดทั้งหมดของ Frame ที่ได้รับ
 * @param type เวอร์ชันโปรโตคอล
 * @return true หาก Frame ถูกต้อง, false หากไม่ถูกต้อง
 */
bool JK_BMS_CheckFrame(uint8_t *data, uint16_t frame_size, bms_type type);

/**
 * @brief Parse (วิเคราะห์) ข้อมูลจาก Status Frame ที่ถูกต้อง
 * @param data Pointer ไปยังจุดเริ่มต้นของ Frame ที่ได้รับ
 * @param type เวอร์ชันโปรโตคอล
 * @param bms_info Pointer ไปยัง struct ที่จะใช้เก็บข้อมูลที่ Parse แล้ว
 * @return true หาก Parse สำเร็จ, false หากมีข้อผิดพลาด (เช่น NULL pointer)
 */
bool JK_BMS_ParseStatusFrame(uint8_t *data, bms_type type, struct jk_bms_battery_info *bms_info);

#endif /* BATTERY_JKBMS_H_ */
