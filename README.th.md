# JKBMS-STM32

ไลบรารี C ขนาดเล็กสำหรับอ่านสถานะจาก **JK BMS** ผ่าน UART/RS485 บน STM32 (HAL)
ส่งคำสั่งขอข้อมูล ตรวจความถูกต้องของ frame แล้ว parse ลง struct ธรรมดา

🇬🇧 [English](README.md)

> **สถานะ:** โปรเจคทดลอง ทดสอบกับ JK BMS ตัวเดียว โปรโตคอล V0 บน STM32F746ZG (Nucleo-144) เท่านั้น ส่วน V1 ยังไม่เคยทดสอบกับฮาร์ดแวร์จริง อ่าน [ข้อจำกัด](#ข้อจำกัดที่ทราบ) ก่อนนำไปใช้ และไลบรารีนี้ **อ่านอย่างเดียว** ตั้งค่า BMS ไม่ได้

## ไฟล์ในโปรเจค

| ไฟล์ | หน้าที่ |
|------|---------|
| [Controllers/Battery/jkbms.h](Controllers/Battery/jkbms.h), [jkbms.c](Controllers/Battery/jkbms.c) | **ตัวไลบรารี** คัดลอกสองไฟล์นี้ไปใช้ |
| [Controllers/Battery/jk_bms_485.h](Controllers/Battery/jk_bms_485.h), [.c](Controllers/Battery/jk_bms_485.c) | เวอร์ชันแรกเก่า เก็บไว้เป็นประวัติ ไม่ควรใช้ (ชื่อ type ซ้ำกับ `jkbms.h`) |
| [Core/Src/main.c](Core/Src/main.c) | ตัวอย่างใช้งานจริง (ดูใน loop ส่วน `USER CODE BEGIN 3`) |
| `JKBMS.ioc` | โปรเจค STM32CubeIDE (STM32F746ZG, UART4 + USART3) |

ต้องการแค่ STM32 HAL (ผ่าน `main.h`) ไม่มี malloc ไม่มี dependency อื่น ถ้าใช้ STM32 ตระกูลอื่นให้แก้ HAL include ใน `main.h`

## เวอร์ชันโปรโตคอล

| Enum | Request frame | Reply | ข้อมูลที่ได้ |
|------|---------------|-------|--------------|
| `BMS_V0` | `4E 57 00 13 …` (21 ไบต์) | `4E 57 …` ลงท้ายด้วย checksum แบบบวก 16 บิต | แรงดันแต่ละเซลล์, อุณหภูมิ, แรงดันรวม, กระแส, SOC, รอบชาร์จ, alarm, ค่า limit |
| `BMS_V1` | `DD A5 03 00 FF FD 77` (7 ไบต์) | `DD …` ลงท้ายด้วย `0x77` | แรงดันรวม, กระแส, SOC, รอบชาร์จ, จำนวนเซลล์, อุณหภูมิ (ไม่มีแรงดันรายเซลล์ / alarm / limit) |

V0 คือโปรโตคอล RS485 ของ JK (ตัวอย่างใช้ 115200 8N1) ถ้าไม่แน่ใจว่า BMS ใช้แบบไหน ลอง V0 ก่อน

## การต่อสาย

```
STM32 UARTx_TX ──► RS485 transceiver DI ─┐
STM32 UARTx_RX ◄── RS485 transceiver RO ─┤── A/B ── พอร์ต RS485 ของ JK BMS
                                         │
                                  GND ───┘ (ต่อกราวด์ร่วมกัน)
```

ไลบรารีเรียกแค่ `HAL_UART_Transmit` **ไม่ได้สลับขา DE/RE ให้** ต้องใช้โมดูล RS485 แบบ auto-direction หรือคุมขา DE/RE เองรอบๆ การเรียกฟังก์ชัน

## วิธีใช้

```c
#include "Battery/jkbms.h"

uint8_t rx[512];
struct jk_bms_battery_info bms;

/* ใน loop ของคุณ */
JK_BMS_RequestStatus(&huart4, BMS_V0);

memset(rx, 0, sizeof rx);
HAL_UART_Receive(&huart4, rx, sizeof rx, 500);   /* timeout เป็นเรื่องปกติ เพราะ reply สั้นกว่า 512 */

if (JK_BMS_CheckFrame(rx, sizeof rx, BMS_V0) &&
    JK_BMS_ParseStatusFrame(rx, BMS_V0, &bms)) {
    float volts = bms.battery_status.battery_voltage * 0.01f;
    float amps  = bms.battery_status.battery_current * 0.01f;   /* V0: + ชาร์จ, − ดิสชาร์จ */
    uint8_t soc = bms.battery_status.battery_soc;
    for (uint8_t i = 0; i < bms.cells_number; i++)
        printf("cell %d: %u mV\n", i + 1, bms.cells_voltage[i].cell_voltage);
}
```

เพิ่ม `Controllers/Battery` ใน include path (ตัวอย่าง include เป็น `"Battery/jkbms.h"`) และเพิ่ม `jkbms.c` เข้า build

## API

```c
void JK_BMS_RequestStatus(UART_HandleTypeDef *huart, bms_type type);
bool JK_BMS_CheckFrame(uint8_t *data, uint16_t frame_size, bms_type type);
bool JK_BMS_ParseStatusFrame(uint8_t *data, bms_type type, struct jk_bms_battery_info *out);
```

- `RequestStatus` – ส่งแบบ blocking (timeout 1 วินาที)
- `CheckFrame` – V0: ตรวจ checksum, V1: ตรวจความยาวและ terminator `0x77` ควรเรียกก่อน parse เสมอ เพราะ `ParseStatusFrame` **ไม่ตรวจสอบ** และอ่านที่ offset คงที่
- `ParseStatusFrame` – คืน `false` เฉพาะกรณีส่ง NULL

### หน่วยของข้อมูล (`struct jk_bms_battery_info`)

| ฟิลด์ | V0 | V1 |
|-------|----|----|
| `battery_status.battery_voltage` | 0.01 V | 0.01 V |
| `battery_status.battery_current` | 0.01 A มีเครื่องหมาย (+ ชาร์จ) | แอมป์เต็มหน่วย ดูข้อจำกัด |
| `battery_status.battery_soc` | % | % |
| `*_temperature*` | °C | °C |
| `battery_status.battery_cycles` | จำนวนรอบ | จำนวนรอบ |
| `cells_number`, `cells_voltage[i].cell_voltage` | จำนวน, mV (สูงสุด 24 เซลล์) | มีแค่จำนวนเซลล์ |
| `battery_alarms` | ค่าดิบ `alarm_data` + `bool` รายบิต | ไม่มีข้อมูล |
| `battery_limits` | แรงดัน charge/discharge 0.01 V, กระแส 1 A | ไม่มีข้อมูล |

ฟิลด์ที่ frame ไม่มีจะไม่ถูกแตะ ถ้าสำคัญให้ล้าง struct เป็น 0 ก่อน

## ข้อจำกัดที่ทราบ

- **การรับข้อมูลเป็น blocking อ่าน 512 ไบต์** `HAL_UART_Receive(…, 512, 500)` จะรอจนครบ timeout เสมอ เพราะ reply สั้นกว่า ใช้ได้แต่เสียเวลาประมาณ 500 ms ต่อรอบ ควรเปลี่ยนเป็น idle-line + DMA (ยังไม่ได้ทำ)
- **`frame_size` ในตัวอย่างคือขนาด buffer** ไม่ใช่ขนาดที่รับจริง `CheckFrame` ใช้เป็นแค่ขอบเขตบน ความยาวจริงอ่านจาก header ของ frame
- **กระแสของ V1 parse เป็น unsigned แล้วหาร 10** (จำนวนเต็ม) กระแสดิสชาร์จและค่าต่ำกว่า 1 A จะผิด และ V1 ยังไม่เคยทดสอบกับฮาร์ดแวร์
- **อุณหภูมิ V1** แปลง Kelvin×10 → °C เป็นจำนวนเต็ม ไม่มีทศนิยม
- **การจับคู่เซนเซอร์อุณหภูมิ V1** ใส่ค่าแรกให้ `power_tube_temperature` ซึ่งอาจไม่ตรงกับเซนเซอร์จริงของ BMS
- ชื่อบิต alarm (`a_protection_309_1/2`) มาจากเอกสารโปรโตคอลต้นฉบับ ควรตรวจกับ BMS ของคุณ
- ไม่ปลอดภัยต่อ interrupt/thread: parser เขียนลง struct ของคุณโดยตรง

## Build ตัวอย่าง

เปิด `JKBMS.ioc` / โปรเจคด้วย STM32CubeIDE แล้ว build `printf` ออกทาง USART3 ที่ 921600 baud

## License

ยังไม่มีไฟล์ license จนกว่าจะเพิ่ม ผู้อื่นยังไม่มีสิทธิ์ที่ระบุชัดเจนในการนำโค้ดไปใช้ซ้ำ
