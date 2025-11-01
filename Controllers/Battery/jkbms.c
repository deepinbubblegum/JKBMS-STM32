/*
 * jkbms.c
 *
 *  Created on: Oct 28, 2025
 *      Author: chaiwit
 */

#include "Battery/jkbms.h"

// --- Frame คำสั่งสำหรับร้องขอข้อมูล (Request Frames) ---
static const uint8_t request_Status_Frame_v0[] = {0x4E, 0x57, 0x00, 0x13, 0x00, 0x00, 0x00, 0x00, 0x06, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x68, 0x00, 0x00, 0x01, 0x29};
static const uint8_t request_Status_Frame_v1[] = {0xDD, 0xA5, 0x03, 0x00, 0xFF, 0xFD, 0x77};

// --- Payload Start Offsets ---
// V0: Payload เริ่มต้นที่ Index 11 (หลัง Header 0x... 0x06 0x03)
#define V0_PAYLOAD_START_OFFSET 11
// V1: Payload เริ่มต้นที่ Index 4 (หลัง Header 0xDD 0x.. 0xLEN_HI 0xLEN_LO)
#define V1_PAYLOAD_START_OFFSET 4

// --- V0 Parser: Offsets (จากจุดเริ่มต้นของข้อมูลหลัง Cell Data) ---
#define V0_OFFSET_TEMP_PWR_TUBE 0   // 0x80
#define V0_OFFSET_TEMP_SENSOR_1 3   // 0x81
#define V0_OFFSET_TEMP_SENSOR_2 6   // 0x82
#define V0_OFFSET_BATT_VOLTAGE 9    // 0x83
#define V0_OFFSET_BATT_CURRENT 12   // 0x84
#define V0_OFFSET_BATT_SOC 15       // 0x85
#define V0_OFFSET_TEMP_COUNT 17     // 0x86
#define V0_OFFSET_BATT_CYCLES 19    // 0x87
#define V0_OFFSET_CYCLE_CAP 22      // 0x89
#define V0_OFFSET_STRINGS_NUM 27    // 0x8A (Ignored)
#define V0_OFFSET_ALARMS 30         // 0x8B
#define V0_OFFSET_BATT_STATUS 33    // 0x8C (Ignored)
#define V0_OFFSET_CHARGE_VOLT 36    // 0x8E
#define V0_OFFSET_DISCHARGE_VOLT 39 // 0x8F
//... (ข้ามไป 24 bytes)
#define V0_OFFSET_DISCHARGE_CURR 63 // 0x97
//... (ข้ามไป 6 bytes)
#define V0_OFFSET_CHARGE_CURR 69 // 0x99

// =================================================================
//                 Static Helper Functions (ภายในไฟล์นี้)
// =================================================================

/**
 * @brief แปลงค่าอุณหภูมิ (V0)
 * 101 -> -1°C, 140 -> -40°C
 */
static int8_t getTemperature_V0(uint16_t value)
{
    if (value > 100)
        return (100 - (int16_t)value);
    return (int8_t)value;
}

/**
 * @brief แปลงค่ากระแส (V0)
 * Bit 15 เป็น sign bit (0=Charge, 1=Discharge)
 */
static int16_t getV0Current(uint16_t value)
{
    // Protocol V0 ใช้ Bit 15 เป็นเครื่องหมาย
    // 0x0000 (Charge) -> Positive
    // 0x8000 (Discharge) -> Negative
    if (value & 0x8000)
    {
        // Discharge (Negative)
        return -((int16_t)(value & 0x7FFF));
    }
    else
    {
        // Charge (Positive)
        return (int16_t)(value & 0x7FFF);
    }
}

/**
 * @brief แปลงอุณหภูมิจาก V1 (Kelvin * 10) เป็น Celsius
 */
static inline int8_t kelvin_x10_to_celsius(uint16_t k_x10)
{
    // (Value / 10.0) - 273.15
    // ใช้การประมาณค่าแบบ Integer
    return (int8_t)((k_x10 / 10) - 273);
}

/**
 * @brief (Helper V0) ดึงค่า uint16_t จาก (Tag, Hi, Lo)
 */
static inline uint16_t get_u16_from_triplet(uint8_t *ptr)
{
    return (uint16_t)ptr[1] << 8 | ptr[2];
}

/**
 * @brief (Helper V0) ดึงค่า uint32_t จาก (Tag, B3, B2, B1, B0)
 */
static inline uint32_t get_u32_from_quintet(uint8_t *ptr)
{
    return (uint32_t)ptr[1] << 24 | (uint32_t)ptr[2] << 16 | (uint32_t)ptr[3] << 8 | ptr[4];
}

/**
 * @brief ตรวจสอบ Checksum ของ V0
 */
static bool check_Frame_Sum_v0(uint8_t *data, uint16_t frame_size)
{
    if (frame_size < 4)
    { // [0x4E, 0x57, LEN_HI, LEN_LO]
        return false;
    }
    // V0 frame: [0x4E, 0x57, LEN_HI, LEN_LO, ..., CHKSUM_HI, CHKSUM_LO]
    uint16_t data_len = (uint16_t)data[2] << 8 | data[3];

    // data_len คือความยาวตั้งแต่ Byte 0 จนถึง *ก่อน* Checksum
    // ขนาด Frame ทั้งหมดคือ data_len + 2 (Checksum)
    if (frame_size < data_len + 2)
    {
        return false; // Frame ไม่สมบูรณ์
    }

    uint16_t computed_sum = 0;
    for (uint16_t i = 0; i < data_len; i++)
    {
        computed_sum += data[i];
    }

    uint16_t remote_sum = (uint16_t)data[data_len] << 8 | data[data_len + 1];
    return (computed_sum == remote_sum);
}

/**
 * @brief ตรวจสอบ Terminator (0x77) ของ V1
 */
static bool check_Frame_Terminator_v1(uint8_t *data, uint16_t frame_size)
{
    if (frame_size < 5)
    { // [0xDD, 0x.., LEN_HI, LEN_LO, 0x77]
        return false;
    }
    // V1 frame: [0xDD, 0x00, LEN_HI, LEN_LO, ...DATA..., 0x77]
    uint16_t data_len = (uint16_t)data[2] << 8 | data[3];

    // ขนาด Frame ทั้งหมด = 4 (Header+Len) + data_len + 1 (Terminator)
    uint16_t expected_frame_size = data_len + 5;

    if (frame_size < expected_frame_size)
    {
        return false; // Frame ไม่สมบูรณ์
    }

    // ตรวจสอบ End of frame marker
    if (data[expected_frame_size - 1] == 0x77)
    {
        return true;
    }
    return false;
}

/**
 * @brief Parse ข้อมูล V0
 */
static void parse_Frame_v0(uint8_t *payload, struct jk_bms_battery_info *bms_info)
{
    // payload เริ่มต้นที่ original_data[11]
    uint8_t cell_data_len = payload[1]; // ความยาวของ block ข้อมูล cell
    uint8_t cells = cell_data_len / 3;
    bms_info->cells_number = cells;

    // 1. Parse Cell Voltages
    for (uint8_t i = 0; i < cells && i < 24; i++)
    {
        bms_info->cells_voltage[i].cell_number = payload[3 * i + 2];
        bms_info->cells_voltage[i].cell_voltage = (uint16_t)payload[3 * i + 3] << 8 | payload[3 * i + 4];
    }

    // 2. Parse Tagged Data
    // base_ptr ชี้ไปที่ Tag ตัวแรก (0x80)
    uint8_t *base_ptr = &payload[cell_data_len + 2];

    bms_info->battery_status.power_tube_temperature = getTemperature_V0(get_u16_from_triplet(&base_ptr[V0_OFFSET_TEMP_PWR_TUBE]));
    bms_info->battery_status.sensor_temperature_1 = getTemperature_V0(get_u16_from_triplet(&base_ptr[V0_OFFSET_TEMP_SENSOR_1]));
    bms_info->battery_status.sensor_temperature_2 = getTemperature_V0(get_u16_from_triplet(&base_ptr[V0_OFFSET_TEMP_SENSOR_2]));

    bms_info->battery_status.battery_voltage = get_u16_from_triplet(&base_ptr[V0_OFFSET_BATT_VOLTAGE]);

    uint16_t raw_current = get_u16_from_triplet(&base_ptr[V0_OFFSET_BATT_CURRENT]);
    bms_info->battery_status.battery_current = getV0Current(raw_current);
    bms_info->battery_status.current_low_byte = base_ptr[V0_OFFSET_BATT_CURRENT + 2]; // LO Byte (สลับกับโค้ดเดิม)
    bms_info->battery_status.current_hi_byte = base_ptr[V0_OFFSET_BATT_CURRENT + 1];  // HI Byte

    bms_info->battery_status.battery_soc = base_ptr[V0_OFFSET_BATT_SOC + 1];                // (Tag, Val)
    bms_info->battery_status.temperature_sensor_count = base_ptr[V0_OFFSET_TEMP_COUNT + 1]; // (Tag, Val)

    bms_info->battery_status.battery_cycles = get_u16_from_triplet(&base_ptr[V0_OFFSET_BATT_CYCLES]);
    bms_info->battery_status.battery_cycle_capacity = get_u32_from_quintet(&base_ptr[V0_OFFSET_CYCLE_CAP]);

    uint16_t alarms = get_u16_from_triplet(&base_ptr[V0_OFFSET_ALARMS]);
    bms_info->battery_alarms.alarm_data = alarms;

    // 3. Parse Alarm Bits (เหมือนเดิม)
    bms_info->battery_alarms.low_capacity = alarms & 0x01;
    bms_info->battery_alarms.power_tube_overtemperature = (alarms >> 1) & 0x01;
    bms_info->battery_alarms.charging_overvoltage = (alarms >> 2) & 0x01;
    bms_info->battery_alarms.discharging_undervoltage = (alarms >> 3) & 0x01;
    bms_info->battery_alarms.battery_over_temperature = (alarms >> 4) & 0x01;
    bms_info->battery_alarms.charging_overcurrent = (alarms >> 5) & 0x01;
    bms_info->battery_alarms.discharging_overcurrent = (alarms >> 6) & 0x01;
    bms_info->battery_alarms.cell_pressure_difference = (alarms >> 7) & 0x01;
    bms_info->battery_alarms.overtemperature_alarm_battery_box = (alarms >> 8) & 0x01;
    bms_info->battery_alarms.battery_low_temperature = (alarms >> 9) & 0x01;
    bms_info->battery_alarms.cell_overvoltage = (alarms >> 10) & 0x01;
    bms_info->battery_alarms.cell_undervoltage = (alarms >> 11) & 0x01;
    bms_info->battery_alarms.a_protection_309_1 = (alarms >> 12) & 0x01;
    bms_info->battery_alarms.a_protection_309_2 = (alarms >> 13) & 0x01;

    // 4. Parse Limits
    bms_info->battery_limits.battery_charge_voltage = get_u16_from_triplet(&base_ptr[V0_OFFSET_CHARGE_VOLT]);
    bms_info->battery_limits.battery_discharge_voltage = get_u16_from_triplet(&base_ptr[V0_OFFSET_DISCHARGE_VOLT]);
    bms_info->battery_limits.battery_discharge_current_limit = get_u16_from_triplet(&base_ptr[V0_OFFSET_DISCHARGE_CURR]);
    bms_info->battery_limits.battery_charge_current_limit = get_u16_from_triplet(&base_ptr[V0_OFFSET_CHARGE_CURR]);
}

/**
 * @brief Parse ข้อมูล V1
 */
static void parse_Frame_v1(uint8_t *payload, struct jk_bms_battery_info *bms_info)
{
    // payload เริ่มต้นที่ original_data[4]
    // โค้ดเดิมใช้ &data[2] ซึ่งทำให้ Index เพี้ยนไป 2

    // Index ที่ถูกต้อง (เทียบกับโค้ดเดิม)
    // เดิม data[2], [3] -> ใหม่ payload[0], [1]
    bms_info->battery_status.battery_voltage = (uint16_t)payload[0] << 8 | payload[1];

    // เดิม data[4], [5] -> ใหม่ payload[2], [3]
    // V1 current เป็น (Value / 10) หน่วยเป็น A
    bms_info->battery_status.battery_current = ((uint16_t)payload[2] << 8 | payload[3]) / 10;

    // เดิม data[21] -> ใหม่ payload[19]
    bms_info->battery_status.battery_soc = (uint8_t)payload[19];

    // เดิม data[10], [11] -> ใหม่ payload[8], [9]
    bms_info->battery_status.battery_cycles = (uint16_t)payload[8] << 8 | payload[9];

    // เดิม data[23] -> ใหม่ payload[21]
    bms_info->cells_number = payload[21];

    // เดิม data[24] -> ใหม่ payload[22]
    bms_info->battery_status.temperature_sensor_count = (uint8_t)payload[22];

    if (bms_info->battery_status.temperature_sensor_count > 0)
    {
        // เดิม data[25], [26] -> ใหม่ payload[23], [24]
        uint16_t temp_k_x10 = (uint16_t)payload[23] << 8 | payload[24];
        bms_info->battery_status.power_tube_temperature = kelvin_x10_to_celsius(temp_k_x10);
    }
    if (bms_info->battery_status.temperature_sensor_count > 1)
    {
        // เดิม data[27], [28] -> ใหม่ payload[25], [26]
        uint16_t temp_k_x10 = (uint16_t)payload[25] << 8 | payload[26];
        bms_info->battery_status.sensor_temperature_1 = kelvin_x10_to_celsius(temp_k_x10);
    }
    if (bms_info->battery_status.temperature_sensor_count > 2)
    {
        // เดิม data[29], [30] -> ใหม่ payload[27], [28]
        uint16_t temp_k_x10 = (uint16_t)payload[27] << 8 | payload[28];
        bms_info->battery_status.sensor_temperature_2 = kelvin_x10_to_celsius(temp_k_x10);
    }

    // V1 ไม่มีข้อมูล Cell Voltage ใน Status Frame นี้
    // V1 ไม่มีข้อมูล Limits ใน Status Frame นี้
    // V1 ไม่มีข้อมูล Alarms ใน Status Frame นี้
}

// =================================================================
//                 Public Functions (ตามที่ .h ประกาศไว้)
// =================================================================

/**
 * @brief ส่งคำสั่งร้องขอข้อมูลสถานะ (Status Frame)
 */
void JK_BMS_RequestStatus(UART_HandleTypeDef *huart, bms_type type)
{
    if (huart == NULL)
        return;

    if (type == BMS_V1)
    {
        HAL_UART_Transmit(huart, (uint8_t *)request_Status_Frame_v1, sizeof(request_Status_Frame_v1), 1000);
    }
    else
    {
        HAL_UART_Transmit(huart, (uint8_t *)request_Status_Frame_v0, sizeof(request_Status_Frame_v0), 1000);
    }
}

/**
 * @brief ตรวจสอบความถูกต้องของ Frame
 */
bool JK_BMS_CheckFrame(uint8_t *data, uint16_t frame_size, bms_type type)
{
    if (data == NULL)
        return false;

    if (type == BMS_V1)
    {
        return check_Frame_Terminator_v1(data, frame_size);
    }
    else
    {
        return check_Frame_Sum_v0(data, frame_size);
    }
}

/**
 * @brief Parse ข้อมูลจาก Status Frame
 */
bool JK_BMS_ParseStatusFrame(uint8_t *data, bms_type type, struct jk_bms_battery_info *bms_info)
{
    if (data == NULL || bms_info == NULL)
    {
        return false;
    }

    if (type == BMS_V1)
    {
        // Payload V1 เริ่มต้นที่ Byte 4
        parse_Frame_v1(&data[V1_PAYLOAD_START_OFFSET], bms_info);
    }
    else
    {
        // Payload V0 เริ่มต้นที่ Byte 11
        parse_Frame_v0(&data[V0_PAYLOAD_START_OFFSET], bms_info);
    }

    return true;
}