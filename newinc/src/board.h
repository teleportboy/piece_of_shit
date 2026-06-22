// IncV3 register-dump stand — board configuration.
// Pin map confirmed from IncV3 schematic (docs/IncV3_schematic.pdf).
#pragma once
#include <stdint.h>

// ---- Core clock: LPC824 runs on internal IRC 12 MHz (no PLL; SystemInit not called) ----
#define F_CPU            12000000UL

// ---- Pin map (all on port 0, PIO0_x) ----
#define PIN_SPI_SCK      13   // -> ISM330 SCL
#define PIN_SPI_MOSI     23   // -> ISM330 SDA/SDI
#define PIN_SPI_MISO     17   // <- ISM330 SDO
#define PIN_SPI_SSEL     12   // -> ISM330 CS (HW SSEL0, active low)  [also LPC824 ISP pin]
#define PIN_ISM_INT1      4   // <- ISM330 INT1 (data-ready)
#define PIN_UART_TXD     14   // -> MAX14783 DI
#define PIN_UART_RXD     11   // <- MAX14783 RO
#define PIN_RS485_DE     15   // -> MAX14783 DE+/RE  (1 = transmit, 0 = receive)
#define PIN_WD_KICK      10   // -> TPS3823 WDI (toggle to keep alive)
#define PIN_INC_PWR       1   // -> SY6283 EN (1 = sensor powered)

// ---- Interface configuration ----
#define UART_BAUD        115200UL
#define SPI_HZ           1000000UL   // 1 MHz SPI clock (ISM330 max = 10 MHz)

// ISM330DLC primary SPI = Mode 3 (CPOL=1, CPHA=1) per datasheet sec 6.5.
#define ISM_SPI_CPOL     1
#define ISM_SPI_CPHA     1

// ---- Stand timing ----
#define WD_KICK_MS       50          // watchdog toggle period
#define DATA_PERIOD_MS   200         // live accel/gyro/temp print period
#define DUMP_PERIOD_MS   3000        // full register-dump period
#define SENSOR_TURNON_MS 60          // wait after powering sensor (Ton = 35 ms)
