# ISM330DLC — полная карта регистров

> Сгенерировано из даташита (DocID030686 Rev 2) workflow-извлечением → `docs/ism330dlc_regmap.json`.
> Регенерация: `python3 tools/gen_ism330_regs.py`.

## SPI-протокол (раздел 6.5)

- **SPI mode 3** — CPOL=1, CPHA=1 (клок idle HIGH, данные защёлкиваются по фронту rising).
- Макс. SCLK: **10 МГц**. CS active LOW.
- Чтение: первый байт `0x80 | addr` (bit7=1=read), далее N байт данных.
- Запись: первый байт `addr` (bit7=0=write), далее N байт.
- Автоинкремент адреса при мультибайтовом доступе — бит **IF_INC** в CTRL3_C (по умолчанию 1).
- 3-wire режим — бит **SIM** в CTRL3_C (по умолчанию 0 = 4-wire).

## Масштабы и константы

- WHO_AM_I = **0x6A**, turn-on ≈ 35 мс.
- Акселерометр (mg/LSB): ±2 g=0.061, ±4 g=0.122, ±8 g=0.244, ±16 g=0.488
- Гироскоп (mdps/LSB): ±125 dps=4.375, ±250 dps=8.75, ±500 dps=17.5, ±1000 dps=35, ±2000 dps=70
- Температура: 256 LSB/°C, 0 LSB = 25 °C → `T = 25 + raw/256`.

> Source: ST ISM330DLC datasheet DocID030686 Rev 2 (`docs/ISM330DLC_datasheet.pdf`). Note: the requested 'pages 12-16' were the TOC/overview; the mechanical/electrical tables are actually on PDF pages ~20-23 (Table 3 Mechanical characteristics, Table 4 Electrical characteristics, Table 5 Temperature sensor).
> 
> WHO_AM_I (reg 0Fh, Table 49): fixed value 6Ah = 0x6A = 0b01101010 (read-only).
> 
> Accel sensitivity LA_So (Table 3): typical values after factory calibration/trimming, tolerance ±3%. mg/LSB per full scale as listed.
> 
> Gyro sensitivity G_So (Table 3): typical, tolerance ±3%. mdps/LSB per full scale as listed.
> 
> Temperature (Table 5): TSen = 256 LSB/°C (typ). Output is 0 LSB (typ) at 25 °C, so converted temp = 25 + (raw/256) °C. Temperature offset Toff spec ±15 °C; ADC resolution 16-bit; stabilization time 500 µs; refresh rate 52 Hz.
> 
> Turn-on time Ton (Table 4 Electrical characteristics) = 35 ms (typ). Temperature stabilization time = 500 µs from power-on bit to valid temp data.
> 
> ACCEL ODR (CTRL1_XL reg 10h, bits ODR_XL[3:0] = CTRL1_XL[7:4], Table 52): codes give same Hz in both XL_HM_MODE=1 and =0 EXCEPT code 1011 which is 1.6 Hz (low power only) when XL_HM_MODE=1 but 12.5 Hz (high performance) when XL_HM_MODE=0. Codes 1100/1101/1110/1111 (i.e. ODR_XL3=1 & ODR_XL2=1) = Not allowed. Default 0000. FS_XL[1:0] (CTRL1_XL bits[3:2]): 00=±2g, 01=±16g, 10=±4g, 11=±8g (note non-monotonic mapping, default 00=±2g).
> 
> GYRO ODR (CTRL2_G reg 11h, bits ODR_G[3:0] = CTRL2_G[7:4], Table 55): code 1011 = Not available; codes 11xx not listed. Default 0000. Full-scale: FS_G[1:0] (CTRL2_G bits[3:2]): 00=±250, 01=±500, 10=±1000, 11=±2000 dps; plus separate FS_125 bit (CTRL2_G bit1): 1 = ±125 dps (overrides FS_G), default 0. CTRL2_G bit0 must be 0.

## Карта регистров (основной банк)

| Addr | Регистр | R/W | Reset |
|------|---------|-----|-------|
| 0x00 | RESERVED | - | - |
| 0x01 | FUNC_CFG_ACCESS | RW | 0x00 |
| 0x02 | RESERVED | - | - |
| 0x03 | RESERVED | - | - |
| 0x04 | SENSOR_SYNC_TIME_FRAME | RW | 0x00 |
| 0x05 | SENSOR_SYNC_RES_RATIO | RW | 0x00 |
| 0x06 | FIFO_CTRL1 | RW | 0x00 |
| 0x07 | FIFO_CTRL2 | RW | 0x00 |
| 0x08 | FIFO_CTRL3 | RW | 0x00 |
| 0x09 | FIFO_CTRL4 | RW | 0x00 |
| 0x0A | FIFO_CTRL5 | RW | 0x00 |
| 0x0B | DRDY_PULSE_CFG | RW | 0x00 |
| 0x0C | RESERVED | - | - |
| 0x0D | INT1_CTRL | RW | 0x00 |
| 0x0E | INT2_CTRL | RW | 0x00 |
| 0x0F | WHO_AM_I | R | 0x6A |
| 0x10 | CTRL1_XL | RW | 0x00 |
| 0x11 | CTRL2_G | RW | 0x00 |
| 0x12 | CTRL3_C | RW | 0x04 |
| 0x13 | CTRL4_C | RW | 0x00 |
| 0x14 | CTRL5_C | RW | 0x00 |
| 0x15 | CTRL6_C | RW | 0x00 |
| 0x16 | CTRL7_G | RW | 0x00 |
| 0x17 | CTRL8_XL | RW | 0x00 |
| 0x18 | CTRL9_XL | RW | 0xE0 |
| 0x19 | CTRL10_C | RW | 0x00 |
| 0x1A | MASTER_CONFIG | RW | 0x00 |
| 0x1B | WAKE_UP_SRC | R | output |
| 0x1C | TAP_SRC | R | output |
| 0x1D | D6D_SRC | R | output |
| 0x1E | STATUS_REG / STATUS_SPIAux | R | output |
| 0x1F | RESERVED | - | - |
| 0x20 | OUT_TEMP_L | R | output |
| 0x21 | OUT_TEMP_H | R | output |
| 0x22 | OUTX_L_G | R | output |
| 0x23 | OUTX_H_G | R | output |
| 0x24 | OUTY_L_G | R | output |
| 0x25 | OUTY_H_G | R | output |
| 0x26 | OUTZ_L_G | R | output |
| 0x27 | OUTZ_H_G | R | output |
| 0x28 | OUTX_L_XL | R | output |
| 0x29 | OUTX_H_XL | R | output |
| 0x2A | OUTY_L_XL | R | output |
| 0x2B | OUTY_H_XL | R | output |
| 0x2C | OUTZ_L_XL | R | output |
| 0x2D | OUTZ_H_XL | R | output |
| 0x2E | SENSORHUB1_REG | R | output |
| 0x2F | SENSORHUB2_REG | R | output |
| 0x30 | SENSORHUB3_REG | R | output |
| 0x31 | SENSORHUB4_REG | R | output |
| 0x32 | SENSORHUB5_REG | R | output |
| 0x33 | SENSORHUB6_REG | R | output |
| 0x34 | SENSORHUB7_REG | R | output |
| 0x35 | SENSORHUB8_REG | R | output |
| 0x36 | SENSORHUB9_REG | R | output |
| 0x37 | SENSORHUB10_REG | R | output |
| 0x38 | SENSORHUB11_REG | R | output |
| 0x39 | SENSORHUB12_REG | R | output |
| 0x3A | FIFO_STATUS1 | R | output |
| 0x3B | FIFO_STATUS2 | R | output |
| 0x3C | FIFO_STATUS3 | R | output |
| 0x3D | FIFO_STATUS4 | R | output |
| 0x3E | FIFO_DATA_OUT_L | R | output |
| 0x3F | FIFO_DATA_OUT_H | R | output |
| 0x40 | TIMESTAMP0_REG | R | output |
| 0x41 | TIMESTAMP1_REG | R | output |
| 0x42 | TIMESTAMP2_REG | RW | output |
| 0x43-0x4C | RESERVED | - | - |
| 0x4D | SENSORHUB13_REG | R | output |
| 0x4E | SENSORHUB14_REG | R | output |
| 0x4F | SENSORHUB15_REG | R | output |
| 0x50 | SENSORHUB16_REG | R | output |
| 0x51 | SENSORHUB17_REG | R | output |
| 0x52 | SENSORHUB18_REG | R | output |
| 0x53 | FUNC_SRC1 | R | output |
| 0x54 | FUNC_SRC2 | R | output |
| 0x55-0x57 | RESERVED | - | - |
| 0x58 | TAP_CFG | RW | 0x00 |
| 0x59 | TAP_THS_6D | RW | 0x00 |
| 0x5A | INT_DUR2 | RW | 0x00 |
| 0x5B | WAKE_UP_THS | RW | 0x00 |
| 0x5C | WAKE_UP_DUR | RW | 0x00 |
| 0x5D | FREE_FALL | RW | 0x00 |
| 0x5E | MD1_CFG | RW | 0x00 |
| 0x5F | MD2_CFG | RW | 0x00 |
| 0x60 | MASTER_CMD_CODE | RW | 0x00 |
| 0x61 | SENS_SYNC_SPI_ERROR_CODE | RW | 0x00 |
| 0x62-0x65 | RESERVED | - | - |
| 0x66 | OUT_MAG_RAW_X_L | R | output |
| 0x67 | OUT_MAG_RAW_X_H | R | output |
| 0x68 | OUT_MAG_RAW_Y_L | R | output |
| 0x69 | OUT_MAG_RAW_Y_H | R | output |
| 0x6A | OUT_MAG_RAW_Z_L | R | output |
| 0x6B | OUT_MAG_RAW_Z_H | R | output |
| 0x6C-0x6E | RESERVED | - | - |
| 0x6F | INT_OIS | RW | 0x00 |
| 0x70 | CTRL1_OIS | RW | 0x00 |
| 0x71 | CTRL2_OIS | RW | 0x00 |
| 0x72 | CTRL3_OIS | RW | 0x00 |
| 0x73 | X_OFS_USR | RW | 0x00 |
| 0x74 | Y_OFS_USR | RW | 0x00 |
| 0x75 | Z_OFS_USR | RW | 0x00 |
| 0x76-0x7F | RESERVED | - | - |

## Битовые поля регистров

### 0x01 — FUNC_CFG_ACCESS

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | FUNC_CFG_EN | Enable access to the embedded functions configuration registers. Default value: 0. | 0: register access disabled; 1: register access enabled |
| 6:0 | (reserved) | Must be set to 0 for correct operation of the device. | 0 |

### 0x04 — SENSOR_SYNC_TIME_FRAME

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:4 | (reserved) | Must be set to 0 for correct operation of the device. | 0 |
| 3:0 | TPH_[3:0] | Sensor synchronization time frame with the step of 500 ms and full range of 5 s. Unsigned 8-bit. Default value: 0000 0000 (sensor sync disabled). |  |

### 0x05 — SENSOR_SYNC_RES_RATIO

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:2 | (reserved) | Must be set to 0 for correct operation of the device. | 0 |
| 1:0 | RR_[1:0] | Resolution ratio of error code for sensor synchronization. | 00: SensorSync, Res_Ratio = 2^-11; 01: Res_Ratio = 2^-12; 10: Res_Ratio = 2^-13; 11: Res_Ratio = 2^-14 |

### 0x06 — FIFO_CTRL1

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | FTH_[7:0] | FIFO threshold level setting (lower 8 bits). Default value: 0000 0000. Watermark flag rises when the number of bytes written to FIFO after the next write is greater than or equal to the threshold level. Minimum resolution for the FIFO is 1 LSB = 2 bytes (1 word). For complete watermark threshold consider FTH_[10:8] in FIFO_CTRL2 (07h). |  |

### 0x07 — FIFO_CTRL2

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:4 | (reserved) | Must be set to 0 for correct operation of the device. | 0 |
| 3 | FIFO_TEMP_EN | Enable the temperature data storage in FIFO. Default: 0. | 0: temperature not included in FIFO; 1: temperature included in FIFO |
| 2:0 | FTH_[10:8] | FIFO threshold level setting (upper 3 bits). Default value: 0000. Watermark flag rises when the number of bytes written to FIFO after the next write is greater than or equal to the threshold level. Minimum resolution for the FIFO is 1 LSB = 2 bytes (1 word). For complete watermark threshold consider FTH_[7:0] in FIFO_CTRL1 (06h). |  |

### 0x08 — FIFO_CTRL3

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:6 | (reserved) | Must be set to 0 for correct operation of the device. | 0 |
| 5:3 | DEC_FIFO_GYRO[2:0] | Gyro FIFO (first data set) decimation setting. Default: 000. | 000: Gyro sensor not in FIFO; 001: No decimation; 010: factor 2; 011: factor 3; 100: factor 4; 101: factor 8; 110: factor 16; 111: factor 32 |
| 2:0 | DEC_FIFO_XL[2:0] | Accelerometer FIFO (second data set) decimation setting. Default: 000. | 000: Accelerometer sensor not in FIFO; 001: No decimation; 010: factor 2; 011: factor 3; 100: factor 4; 101: factor 8; 110: factor 16; 111: factor 32 |

### 0x09 — FIFO_CTRL4

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | STOP_ON_FTH | Enable FIFO threshold level use. Default value: 0. | 0: FIFO depth is not limited; 1: FIFO depth is limited to threshold level |
| 6 | ONLY_HIGH_DATA | 8-bit data storage in FIFO. Default: 0. | 0: disable MSByte only memorization in FIFO for XL and Gyro; 1: enable MSByte only memorization in FIFO for XL and Gyro |
| 5:3 | DEC_DS4_FIFO[2:0] | Fourth FIFO data set decimation setting. Default: 000. | 000: Fourth FIFO data set not in FIFO; 001: No decimation; 010: factor 2; 011: factor 3; 100: factor 4; 101: factor 8; 110: factor 16; 111: factor 32 |
| 2:0 | DEC_DS3_FIFO[2:0] | Third FIFO data set decimation setting. Default: 000. | 000: Third FIFO data set not in FIFO; 001: No decimation; 010: factor 2; 011: factor 3; 100: factor 4; 101: factor 8; 110: factor 16; 111: factor 32 |

### 0x0A — FIFO_CTRL5

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | (reserved) | Must be set to 0 for correct operation of the device. | 0 |
| 6:3 | ODR_FIFO_[3:0] | FIFO ODR selection, setting FIFO_MODE also. Default: 0000. If the device works at an ODR slower than the one selected, FIFO ODR is limited to that ODR value; these bits are effective if DATA_VALID_SEL FIFO bit of MASTER_CONFIG (1Ah) is set to 0. | 0000: FIFO disabled; 0001: 12.5 Hz; 0010: 26 Hz; 0011: 52 Hz; 0100: 104 Hz; 0101: 208 Hz; 0110: 416 Hz; 0111: 833 Hz; 1000: 1.66 kHz; 1001: 3.33 kHz; 1010: 6.66 kHz |
| 2:0 | FIFO_MODE_[2:0] | FIFO mode selection bits, setting ODR_FIFO also. Default value: 000. | 000: Bypass mode (FIFO disabled); 001: FIFO mode, stops collecting when FIFO full; 010: Reserved; 011: Continuous mode until trigger deasserted, then FIFO mode; 100: Bypass mode until trigger deasserted, then Continuous mode; 101: Reserved; 110: Continuous mode (if FIFO full, new sample overwrites older); 111: Reserved |

### 0x0B — DRDY_PULSE_CFG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | DRDY_PULSED | Enable pulsed data-ready mode. Default value: 0. | 0: Data-ready latched mode (returns to 0 only after output data read); 1: Data-ready pulsed mode (pulses are 75 us long) |
| 6:0 | (reserved) | Must be set to 0 for correct operation of the device. | 0 |

### 0x0D — INT1_CTRL

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | (reserved) | Reserved (default 0). | 0 |
| 6 | (reserved) | Reserved (default 0). | 0 |
| 5 | INT1_FULL_FLAG | FIFO full flag interrupt enable on INT1 pad. Default value: 0. | 0: disabled; 1: enabled |
| 4 | INT1_FIFO_OVR | FIFO overrun interrupt on INT1 pad. Default value: 0. | 0: disabled; 1: enabled |
| 3 | INT1_FTH | FIFO threshold interrupt on INT1 pad. Default value: 0. | 0: disabled; 1: enabled |
| 2 | INT1_BOOT | Boot status available on INT1 pad. Default value: 0. | 0: disabled; 1: enabled |
| 1 | INT1_DRDY_G | Gyroscope Data Ready on INT1 pad. Default value: 0. | 0: disabled; 1: enabled |
| 0 | INT1_DRDY_XL | Accelerometer Data Ready on INT1 pad. Default value: 0. | 0: disabled; 1: enabled |

### 0x0E — INT2_CTRL

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | (reserved) | Reserved (default 0). | 0 |
| 6 | (reserved) | Reserved (default 0). | 0 |
| 5 | INT2_FULL_FLAG | FIFO full flag interrupt enable on INT2 pad. Default value: 0. | 0: disabled; 1: enabled |
| 4 | INT2_FIFO_OVR | FIFO overrun interrupt on INT2 pad. Default value: 0. | 0: disabled; 1: enabled |
| 3 | INT2_FTH | FIFO threshold interrupt on INT2 pad. Default value: 0. | 0: disabled; 1: enabled |
| 2 | INT2_DRDY_TEMP | Temperature Data Ready on INT2 pad. Default value: 0. | 0: disabled; 1: enabled |
| 1 | INT2_DRDY_G | Gyroscope Data Ready on INT2 pad. Default value: 0. | 0: disabled; 1: enabled |
| 0 | INT2_DRDY_XL | Accelerometer Data Ready on INT2 pad. Default value: 0. | 0: disabled; 1: enabled |

### 0x0F — WHO_AM_I

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | WHO_AM_I | Device identification register. Read-only. Value is fixed at 6Ah (binary 0110 1010). | 6Ah |

### 0x10 — CTRL1_XL

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:4 | ODR_XL[3:0] | Accelerometer output data rate and power mode selection. Default 0000. Selected rate depends on XL_HM_MODE (CTRL6_C bit XL_HM_MODE). | 0000: Power-down; 0011: 1.6Hz (LP only, HM=1) / 12.5Hz (HM=0); 0001: 12.5Hz; 0010: 26Hz; 0011: 52Hz; 0100: 104Hz (normal/HP); 0101: 208Hz (normal/HP); 0110: 416Hz (HP); 0111: 833Hz (HP); 1000: 1.66kHz (HP); 1001: 3.33kHz (HP); 1010: 6.66kHz (HP); 11xx: Not allowed. (When XL_HM_MODE=1 the lower rates are low-power/normal modes; when XL_HM_MODE=0 all are high performance) |
| 3:2 | FS_XL[1:0] | Accelerometer full-scale selection. Default 00. | 00: +/-2 g; 01: +/-16 g; 10: +/-4 g; 11: +/-8 g |
| 1 | LPF1_BW_SEL | Accelerometer digital LPF (LPF1) bandwidth selection. For bandwidth selection refer to CTRL8_XL (17h). |  |
| 0 | BW0_XL | Accelerometer analog chain bandwidth selection (only for accelerometer ODR >= 1.67 kHz). | 0: BW @ 1.5 kHz; 1: BW @ 400 Hz |

### 0x11 — CTRL2_G

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:4 | ODR_G[3:0] | Gyroscope output data rate selection. Default 0000. Selected rate depends on G_HM_MODE. | 0000: Power-down; 0001: 12.5Hz; 0010: 26Hz; 0011: 52Hz; 0100: 104Hz (normal/HP); 0101: 208Hz (normal/HP); 0110: 416Hz (HP); 0111: 833Hz (HP); 1000: 1.66kHz (HP); 1001: 3.33kHz (HP); 1010: 6.66kHz (HP); 1011: Not available. (When G_HM_MODE=1 the lower rates are low-power/normal modes; when G_HM_MODE=0 all are high performance) |
| 3:2 | FS_G[1:0] | Gyroscope full-scale selection. Default 00. | 00: +/-250 dps; 01: +/-500 dps; 10: +/-1000 dps; 11: +/-2000 dps |
| 1 | FS_125 | Gyroscope full-scale at +/-125 dps. Default 0. | 0: disabled; 1: enabled |
| 0 | (reserved) | This bit must be set to '0' for the correct operation of the device. | 0 |

### 0x12 — CTRL3_C

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | BOOT | Reboots memory content. Default 0. | 0: normal mode; 1: reboot memory content |
| 6 | BDU | Block Data Update. Default 0. | 0: continuous update; 1: output registers not updated until MSB and LSB have been read |
| 5 | H_LACTIVE | Interrupt activation level. Default 0. | 0: interrupt output pads active high; 1: interrupt output pads active low |
| 4 | PP_OD | Push-pull/open-drain selection on INT1 and INT2 pads. Default 0. | 0: push-pull mode; 1: open-drain mode |
| 3 | SIM | SPI Serial Interface Mode selection. Default 0. | 0: 4-wire interface; 1: 3-wire interface |
| 2 | IF_INC | Register address automatically incremented during a multiple byte access with a serial interface (I2C or SPI). Default 1. | 0: disabled; 1: enabled |
| 1 | BLE | Big/Little Endian Data selection. Default 0. | 0: data LSB @ lower address; 1: data MSB @ lower address |
| 0 | SW_RESET | Software reset. Default 0. This bit is automatically cleared. | 0: normal mode; 1: reset device |

### 0x13 — CTRL4_C

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | DEN_XL_EN | Extend DEN functionality to accelerometer sensor. Default 0. | 0: disabled; 1: enabled |
| 6 | SLEEP | Gyroscope sleep mode enable. Default 0. | 0: disabled; 1: enabled |
| 5 | INT2_on_INT1 | All interrupt signals available on INT1 pad enable. Default 0. | 0: interrupt signals divided between INT1 and INT2 pads; 1: all interrupt signals in logic or on INT1 pad |
| 4 | DEN_DRDY_INT1 | DEN DRDY signal on INT1 pad. Default 0. | 0: disabled; 1: enabled |
| 3 | DRDY_MASK | Configuration 1 data available enable bit. Default 0. | 0: DA timer disabled; 1: DA timer enabled |
| 2 | I2C_disable | Disable I2C interface. Default 0. | 0: both I2C and SPI enabled; 1: I2C disabled, SPI only |
| 1 | LPF1_SEL_G | Enable gyroscope digital LPF1 if auxiliary SPI is disabled; the bandwidth can be selected through FTYPE[1:0] in CTRL6_C (15h). Default 0. | 0: disabled; 1: enabled |
| 0 | (reserved) | This bit must be set to '0' for the correct operation of the device. | 0 |

### 0x14 — CTRL5_C

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:5 | ROUNDING[2:0] | Circular burst-mode (rounding) read from output registers through the primary interface. Default 000. | 000: No rounding; 001: Accelerometer only; 010: Gyroscope only; 011: Gyroscope + accelerometer; 100: SENSORHUB1_REG(2Eh) to SENSORHUB6_REG(33h) only; 101: Accelerometer + SENSORHUB1_REG(2Eh) to SENSORHUB6_REG(33h); 110: Gyroscope + accelerometer + SENSORHUB1_REG(2Eh) to SENSORHUB6_REG(33h) and SENSORHUB7_REG(34h) to SENSORHUB12_REG(39h); 111: Gyroscope + accelerometer + SENSORHUB1_REG(2Eh) to SENSORHUB6_REG(33h) |
| 4 | DEN_LH | DEN active level configuration. Default 0. | 0: active low; 1: active high |
| 3:2 | ST_G[1:0] | Angular rate sensor (gyroscope) self-test enable. Default 00. | 00: Normal mode (self-test disabled); 01: Positive sign self-test; 10: Not allowed; 11: Negative sign self-test |
| 1:0 | ST_XL[1:0] | Linear acceleration sensor (accelerometer) self-test enable. Default 00. | 00: Normal mode (self-test disabled); 01: Positive sign self-test; 10: Negative sign self-test; 11: Not allowed |

### 0x15 — CTRL6_C

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | TRIG_EN | DEN data edge-sensitive trigger enable. Refer to Table 67 (trigger mode selection, combined with LVL1_EN and LVL2_EN). | TRIG_EN,LVL1_EN,LVL2_EN = 100: Edge-sensitive trigger; 010: Level-sensitive trigger; 011: Level-sensitive latched; 110: Level-sensitive FIFO enable |
| 6 | LVL1_EN | DEN data level-sensitive trigger enable. Refer to Table 67 (combined with TRIG_EN and LVL2_EN). | See TRIG_EN/LVL1_EN/LVL2_EN combinations: 100/010/011/110 |
| 5 | LVL2_EN | DEN level-sensitive latched enable. Refer to Table 67 (combined with TRIG_EN and LVL1_EN). | See TRIG_EN/LVL1_EN/LVL2_EN combinations: 100/010/011/110 |
| 4 | XL_HM_MODE | High-performance operating mode disable for accelerometer. Default 0. | 0: high-performance operating mode enabled; 1: high-performance operating mode disabled |
| 3 | USR_OFF_W | Weight of XL user offset bits of registers X_OFS_USR (73h), Y_OFS_USR (74h), Z_OFS_USR (75h). | 0: 2^-10 g/LSB; 1: 2^-6 g/LSB |
| 2 | (reserved) | This bit must be set to '0' for the correct operation of the device. | 0 |
| 1:0 | FTYPE[1:0] | Gyroscope low-pass filter (LPF1) bandwidth selection. Table 68 shows selectable bandwidth values (available if auxiliary SPI is disabled). BW depends on gyroscope ODR. | Per FTYPE @ ODR 800Hz/1.6kHz/3.3kHz/6.6kHz: 00: 245/315/343/351 Hz; 01: 195/224/234/237 Hz; 10: 155/168/172/173 Hz; 11: 293/505/925/937 Hz |

### 0x16 — CTRL7_G

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | G_HM_MODE | High-performance operating mode disable for gyroscope. Default: 0 | 0: high-performance mode enabled; 1: high-performance mode disabled |
| 6 | HP_EN_G | Gyroscope digital high-pass filter enable. Filter enabled only if gyro is in HP mode. Default: 0 | 0: HPF disabled; 1: HPF enabled |
| 5:4 | HPM_G[1:0] | Gyroscope digital HP filter cutoff selection. Default: 00 | 00 = 16 mHz; 01 = 65 mHz; 10 = 260 mHz; 11 = 1.04 Hz |
| 3 | (reserved) | Must be set to 0 for correct operation of the device | 0 |
| 2 | ROUNDING_STATUS | Source register rounding function on WAKE_UP_SRC (1Bh), TAP_SRC (1Ch), D6D_SRC (1Dh), STATUS_REG (1Eh) and FUNC_SRC1 (53h) registers in the primary interface. Default: 0 | 0: rounding disabled; 1: rounding enabled |
| 1 | (reserved) | Must be set to 0 for correct operation of the device | 0 |
| 0 | (reserved) | Must be set to 0 for correct operation of the device | 0 |

### 0x17 — CTRL8_XL

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | LPF2_XL_EN | Accelerometer low-pass filter LPF2 selection. Refer to Figure 9 (bandwidth table 73). | 0: LPF2 not selected; 1: LPF2 selected (see Table 73) |
| 6:5 | HPCF_XL[1:0] | Accelerometer LPF2 and high-pass filter configuration and cutoff setting. Refer to Table 73. | see Table 73 (cutoff ODR/50, ODR/100, ODR/9, ODR/400 depending on path) |
| 4 | HP_REF_MODE | Enable HP filter reference mode. Default: 0. When enabled, the first output data has to be discarded. | 0: disabled; 1: enabled |
| 3 | INPUT_COMPOSITE | Composite filter input selection. Default: 0 | 0: ODR/2 low pass filtered sent to composite filter (default); 1: ODR/4 low pass filtered sent to composite filter |
| 2 | HP_SLOPE_XL_EN | Accelerometer slope filter / high-pass filter selection. Refer to Figure 9 (Table 73). | 0: low-pass path; 1: high-pass (slope) path |
| 1 | (reserved) | Must be set to 0 for correct operation of the device | 0 |
| 0 | LOW_PASS_ON_6D | LPF2 on 6D function selection. Refer to Figure 9. | 0: LPF2 not applied to 6D; 1: LPF2 applied to 6D |

### 0x18 — CTRL9_XL

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | DEN_X | DEN value stored in LSB of X-axis. Default value: 1 | 0: DEN not stored in X-axis LSB; 1: DEN stored in X-axis LSB |
| 6 | DEN_Y | DEN value stored in LSB of Y-axis. Default value: 1 | 0: DEN not stored in Y-axis LSB; 1: DEN stored in Y-axis LSB |
| 5 | DEN_Z | DEN value stored in LSB of Z-axis. Default value: 1 | 0: DEN not stored in Z-axis LSB; 1: DEN stored in Z-axis LSB |
| 4 | DEN_XL_G | DEN stamping sensor selection. Default value: 0 | 0: DEN pin info stamped in the gyroscope axis selected by bits [7:5]; 1: DEN pin info stamped in the accelerometer axis selected by bits [7:5] |
| 3 | (reserved) | Must be set to 0 for correct operation of the device | 0 |
| 2 | SOFT_EN | Enable soft-iron correction algorithm for magnetometer. Effective only if IRON_EN of MASTER_CONFIG (1Ah) and FUNC_EN of CTRL10_C (19h) are set to 1. Default value: 0 | 0: soft-iron correction algorithm disabled; 1: soft-iron correction algorithm enabled |
| 1 | (reserved) | Must be set to 0 for correct operation of the device | 0 |
| 0 | (reserved) | Must be set to 0 for correct operation of the device | 0 |

### 0x19 — CTRL10_C

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | (reserved) | Must be set to 0 for correct operation of the device | 0 |
| 6 | (reserved) | Must be set to 0 for correct operation of the device | 0 |
| 5 | TIMER_EN | Enable timestamp count. The count is saved in TIMESTAMP0_REG (40h), TIMESTAMP1_REG (41h) and TIMESTAMP2_REG (42h). Default: 0 | 0: timestamp count disabled; 1: timestamp count enabled |
| 4 | (reserved) | Must be set to 0 for correct operation of the device | 0 |
| 3 | TILT_EN | Enable tilt calculation. Effective if FUNC_EN bit is set to 1. | 0: tilt calculation disabled; 1: tilt calculation enabled |
| 2 | FUNC_EN | Enable embedded functionalities (tilt, sensor hub and ironing). Default value: 0 | 0: disable functionalities of embedded functions and accelerometer filters; 1: enable functionalities of embedded functions and accelerometer filters |
| 1 | (reserved) | Must be set to 0 for correct operation of the device | 0 |
| 0 | (reserved) | Must be set to 0 for correct operation of the device | 0 |

### 0x1A — MASTER_CONFIG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | DRDY_ON_INT1 | Manage the Master DRDY signal on INT1 pad. Default: 0 | 0: disable Master DRDY on INT1; 1: enable Master DRDY on INT1 |
| 6 | DATA_VALID_SEL_FIFO | Selection of FIFO data-valid signal. Default value: 0 | 0: data-valid signal used to write data in FIFO is the XL/Gyro data-ready; 1: data-valid signal used to write data in FIFO is the sensor hub data-ready |
| 5 | (reserved) | Must be set to 0 for correct operation of the device | 0 |
| 4 | START_CONFIG | Sensor Hub trigger signal selection. Default value: 0 | 0: Sensor hub signal is the XL/Gyro data-ready; 1: Sensor hub signal external from INT2 pad |
| 3 | PULL_UP_EN | Auxiliary I2C pull-up. Default value: 0 | 0: internal pull-up on auxiliary I2C line disabled; 1: internal pull-up on auxiliary I2C line enabled |
| 2 | PASS_THROUGH_MODE | I2C interface pass-through. Default value: 0 | 0: pass-through disabled; 1: pass-through enabled |
| 1 | IRON_EN | Enable hard-iron correction algorithm for magnetometer. Effective if FUNC_EN bit is set to 1. Default value: 0 | 0: hard-iron correction algorithm disabled; 1: hard-iron correction algorithm enabled |
| 0 | MASTER_ON | Sensor hub I2C master enable. Effective if FUNC_EN bit is set to 1. Default: 0 | 0: master I2C of sensor hub disabled; 1: master I2C of sensor hub enabled |

### 0x1B — WAKE_UP_SRC

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | (reserved) | Reserved (read as 0) | 0 |
| 6 | (reserved) | Reserved (read as 0) | 0 |
| 5 | FF_IA | Free-fall event detection status. Default: 0 | 0: free-fall event not detected; 1: free-fall event detected |
| 4 | SLEEP_STATE_IA | Sleep event status. Default value: 0 | 0: sleep event not detected; 1: sleep event detected |
| 3 | WU_IA | Wakeup event detection status. Default value: 0 | 0: wakeup event not detected; 1: wakeup event detected |
| 2 | X_WU | Wakeup event detection status on X-axis. Default value: 0 | 0: wakeup event on X-axis not detected; 1: wakeup event on X-axis detected |
| 1 | Y_WU | Wakeup event detection status on Y-axis. Default value: 0 | 0: wakeup event on Y-axis not detected; 1: wakeup event on Y-axis detected |
| 0 | Z_WU | Wakeup event detection status on Z-axis. Default value: 0 | 0: wakeup event on Z-axis not detected; 1: wakeup event on Z-axis detected |

### 0x1C — TAP_SRC

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | (reserved) | Reserved (read as 0) | 0 |
| 6 | TAP_IA | Tap event detection status. Default: 0 | 0: tap event not detected; 1: tap event detected |
| 5 | SINGLE_TAP | Single-tap event status. Default value: 0 | 0: single tap event not detected; 1: single tap event detected |
| 4 | DOUBLE_TAP | Double-tap event detection status. Default value: 0 | 0: double-tap event not detected; 1: double-tap event detected |
| 3 | TAP_SIGN | Sign of acceleration detected by tap event. Default: 0 | 0: positive sign of acceleration detected by tap event; 1: negative sign of acceleration detected by tap event |
| 2 | X_TAP | Tap event detection status on X-axis. Default value: 0 | 0: tap event on X-axis not detected; 1: tap event on X-axis detected |
| 1 | Y_TAP | Tap event detection status on Y-axis. Default value: 0 | 0: tap event on Y-axis not detected; 1: tap event on Y-axis detected |
| 0 | Z_TAP | Tap event detection status on Z-axis. Default value: 0 | 0: tap event on Z-axis not detected; 1: tap event on Z-axis detected |

### 0x1D — D6D_SRC

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | DEN_DRDY | DEN data-ready signal. Set high when data output is related to the data coming from a DEN active condition. The DEN data-ready signal can be latched or pulsed depending on the dataready_pulsed bit of the DRDY_PULSE_CFG (0Bh) register. | see DRDY_PULSE_CFG (0Bh) for latched/pulsed behavior |
| 6 | D6D_IA | Interrupt active for change position portrait, landscape, face-up, face-down. Default value: 0 | 0: change position not detected; 1: change position detected |
| 5 | ZH | Z-axis high event (over threshold). Default value: 0 | 0: event not detected; 1: event (over threshold) detected |
| 4 | ZL | Z-axis low event (under threshold). Default value: 0 | 0: event not detected; 1: event (under threshold) detected |
| 3 | YH | Y-axis high event (over threshold). Default value: 0 | 0: event not detected; 1: event (over-threshold) detected |
| 2 | YL | Y-axis low event (under threshold). Default value: 0 | 0: event not detected; 1: event (under threshold) detected |
| 1 | XH | X-axis high event (over threshold). Default value: 0 | 0: event not detected; 1: event (over threshold) detected |
| 0 | XL | X-axis low event (under threshold). Default value: 0 | 0: event not detected; 1: event (under threshold) detected |

### 0x20 — OUT_TEMP_L

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | Temp[7:0] | Lower byte of temperature sensor output data. With OUT_TEMP_H (21h) forms a 16-bit word in two's complement (Temp[15:0]), sign extended on the MSB. | two's complement signed |

### 0x21 — OUT_TEMP_H

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | Temp[15:8] | Upper byte of temperature sensor output data. With OUT_TEMP_L (20h) forms a 16-bit word Temp[15:0] in two's complement, sign extended on the MSB. | two's complement signed |

### 0x22 — OUTX_L_G

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | D[7:0] | Pitch axis (X) angular rate value, LSbyte. Full 16-bit value D[15:0] is in two's complement; depends on the interface used. SPI1/I2C: gyro GP chain pitch axis output. SPI2: gyro OIS chain pitch axis output. |  |

### 0x23 — OUTX_H_G

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | D[15:8] | Pitch axis (X) angular rate value, MSbyte. Full 16-bit value D[15:0] is in two's complement; depends on the interface used. SPI1/I2C: gyro GP chain pitch axis output. SPI2: gyro OIS chain pitch axis output. |  |

### 0x24 — OUTY_L_G

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | D[7:0] | Roll axis (Y) angular rate value, LSbyte. Full 16-bit value D[15:0] is in two's complement; depends on the interface used. SPI1/I2C: gyro GP chain roll axis output. SPI2: gyro OIS chain roll axis output. |  |

### 0x25 — OUTY_H_G

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | D[15:8] | Roll axis (Y) angular rate value, MSbyte. Full 16-bit value D[15:0] is in two's complement; depends on the interface used. SPI1/I2C: gyro GP chain roll axis output. SPI2: gyro OIS chain roll axis output. |  |

### 0x26 — OUTZ_L_G

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | D[7:0] | Yaw axis (Z) angular rate value, LSbyte. Full 16-bit value D[15:0] is in two's complement; depends on the interface used. SPI1/I2C: gyro GP chain yaw axis output. SPI2: gyro OIS chain yaw axis output. |  |

### 0x27 — OUTZ_H_G

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | D[15:8] | Yaw axis (Z) angular rate value, MSbyte. Full 16-bit value D[15:0] is in two's complement; depends on the interface used. SPI1/I2C: gyro GP chain yaw axis output. SPI2: gyro OIS chain yaw axis output. |  |

### 0x28 — OUTX_L_XL

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | D[7:0] | X-axis linear acceleration value, LSbyte. 16-bit value in two's complement. Accelerometer data can also be read from AUX SPI @6.6 kHz. |  |

### 0x29 — OUTX_H_XL

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | D[15:8] | X-axis linear acceleration value, MSbyte. 16-bit value in two's complement. Accelerometer data can also be read from AUX SPI @6.6 kHz. |  |

### 0x2A — OUTY_L_XL

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | D[7:0] | Y-axis linear acceleration value, LSbyte. 16-bit value in two's complement. Accelerometer data can also be read from AUX SPI @6.6 kHz. |  |

### 0x2B — OUTY_H_XL

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | D[15:8] | Y-axis linear acceleration value, MSbyte. 16-bit value in two's complement. Accelerometer data can also be read from AUX SPI @6.6 kHz. |  |

### 0x2C — OUTZ_L_XL

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | D[7:0] | Z-axis linear acceleration value, LSbyte. 16-bit value in two's complement. Accelerometer data can also be read from AUX SPI @6.6 kHz. |  |

### 0x2D — OUTZ_H_XL

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | D[15:8] | Z-axis linear acceleration value, MSbyte. 16-bit value in two's complement. Accelerometer data can also be read from AUX SPI @6.6 kHz. |  |

### 0x2E — SENSORHUB1_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | SHub1_[7:0] | First byte associated to external sensors. Content is consistent with the SLAVEx_CONFIG number of read operation configurations (for external sensors from x=0 to x=3). |  |

### 0x2F — SENSORHUB2_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | SHub2_[7:0] | Second byte associated to external sensors. Content is consistent with the SLAVEx_CONFIG number of read operation configurations (for external sensors from x=0 to x=3). |  |

### 0x30 — SENSORHUB3_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | SHub3_[7:0] | Third byte associated to external sensors. Content is consistent with the SLAVEx_CONFIG number of read operation configurations (for external sensors from x=0 to x=3). |  |

### 0x31 — SENSORHUB4_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | SHub4_[7:0] | Fourth byte associated to external sensors. Content is consistent with the SLAVEx_CONFIG number of read operation configurations (for external sensors from x=0 to x=3). |  |

### 0x32 — SENSORHUB5_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | SHub5_[7:0] | Fifth byte associated to external sensors. Content is consistent with the SLAVEx_CONFIG number of read operation configurations (for external sensors from x=0 to x=3). |  |

### 0x33 — SENSORHUB6_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | SHub6_[7:0] | Sixth byte associated to external sensors. Content is consistent with the SLAVEx_CONFIG number of read operation configurations (for external sensors from x=0 to x=3). |  |

### 0x34 — SENSORHUB7_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | SHub7_[7:0] | Seventh byte associated to external sensors. Content is consistent with the SLAVEx_CONFIG number of read operation configurations (for external sensors from x=0 to x=3). |  |

### 0x35 — SENSORHUB8_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | SHub8_[7:0] | Eighth byte associated to external sensors. Content is consistent with the SLAVEx_CONFIG number of read operation configurations (for external sensors from x=0 to x=3). |  |

### 0x36 — SENSORHUB9_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | SHub9_[7:0] | Ninth byte associated to external sensors. Content is consistent with the SLAVEx_CONFIG number of read operation configurations (for external sensors from x=0 to x=3). |  |

### 0x37 — SENSORHUB10_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | SHub10_[7:0] | Tenth byte associated to external sensors. Content is consistent with the SLAVEx_CONFIG number of read operation configurations (for external sensors from x=0 to x=3). |  |

### 0x38 — SENSORHUB11_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | SHub11_[7:0] | Eleventh byte associated to external sensors. Content is consistent with the SLAVEx_CONFIG number of read operation configurations (for external sensors from x=0 to x=3). |  |

### 0x39 — SENSORHUB12_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | SHub12[7:0] | Twelfth byte associated to external sensors. Content is consistent with the SLAVEx_CONFIG number of read operation configurations (for external sensors from x=0 to x=3). |  |

### 0x3A — FIFO_STATUS1

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | DIFF_FIFO_[7:0] | Number of unread words (16-bit axes) stored in FIFO. Lower 8 bits of the DIFF_FIFO count (full count is DIFF_FIFO[10:0], upper bits in FIFO_STATUS2). For proper reading, set BDU in CTRL3_C (12h) to 1. |  |

### 0x3B — FIFO_STATUS2

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | WaterM | FIFO watermark status. Watermark set via FTH_[10:0] in FIFO_CTRL1 (06h) / FIFO_CTRL2 (07h). Default value: 0. | 0: FIFO filling lower than watermark level; 1: FIFO filling equal to or higher than watermark level |
| 6 | OVER_RUN | FIFO overrun status. Default value: 0. | 0: FIFO not completely filled; 1: FIFO completely filled |
| 5 | FIFO_FULL_SMART | Smart FIFO full status. Default value: 0. | 0: FIFO not full; 1: FIFO will be full at the next ODR |
| 4 | FIFO_EMPTY | FIFO empty bit. Default value: 0. | 0: FIFO contains data; 1: FIFO is empty |
| 3 | (reserved) | Bit reads 0 (fixed). |  |
| 2:0 | DIFF_FIFO_[10:8] | Number of unread words (16-bit axes) stored in FIFO. Upper 3 bits of the DIFF_FIFO count; for the complete number of unread samples consider DIFF_FIFO[7:0] in FIFO_STATUS1 (3Ah). |  |

### 0x3C — FIFO_STATUS3

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | FIFO_PATTERN_[7:0] | Word of recursive pattern read at the next reading (lower 8 bits). Full pattern is FIFO_PATTERN[9:0], upper bits in FIFO_STATUS4. For proper reading, set BDU in CTRL3_C (12h) to 1. |  |

### 0x3D — FIFO_STATUS4

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:2 | (reserved) | Bits read 0 (fixed). |  |
| 1:0 | FIFO_PATTERN_[9:8] | Word of recursive pattern read at the next reading (upper 2 bits). For the complete pattern consider FIFO_PATTERN[7:0] in FIFO_STATUS3 (3Ch). For proper reading, set BDU in CTRL3_C (12h) to 1. |  |

### 0x3E — FIFO_DATA_OUT_L

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | DATA_OUT_FIFO_L_[7:0] | FIFO data output (first byte / low byte). For proper reading, set BDU in CTRL3_C (12h) to 1. |  |

### 0x3F — FIFO_DATA_OUT_H

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | DATA_OUT_FIFO_H_[7:0] | FIFO data output (second byte / high byte). For proper reading, set BDU in CTRL3_C (12h) to 1. |  |

### 0x40 — TIMESTAMP0_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | TIMESTAMP0_[7:0] | TIMESTAMP first (least significant) byte data output. The timestamp value is a 24-bit word; its bit resolution is defined by the value set in WAKE_UP_DUR (5Ch). |  |

### 0x41 — TIMESTAMP1_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | TIMESTAMP1_[7:0] | TIMESTAMP second byte data output. The timestamp value is a 24-bit word; its bit resolution is defined by the value set in WAKE_UP_DUR (5Ch). |  |

### 0x42 — TIMESTAMP2_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | TIMESTAMP2_[7:0] | TIMESTAMP third (most significant) byte data output (r/w). The timestamp value is a 24-bit word; its bit resolution is defined by the value set in WAKE_UP_DUR (5Ch). To reset the timer, the AAh value has to be stored in this register. |  |

### 0x4D — SENSORHUB13_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | SHub13_[7:0] | Thirteenth byte associated to external sensors. Content is consistent with the SLAVEx_CONFIG number of read operation configurations (for external sensors from x=0 to x=3). |  |

### 0x4E — SENSORHUB14_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | SHub14_[7:0] | Fourteenth byte associated to external sensors. Content is consistent with the SLAVEx_CONFIG number of read operation configurations (for external sensors from x=0 to x=3). |  |

### 0x4F — SENSORHUB15_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | SHub15_[7:0] | Fifteenth byte associated to external sensors. Content is consistent with the SLAVEx_CONFIG number of read operation configurations (for external sensors from x=0 to x=3). |  |

### 0x50 — SENSORHUB16_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | SHub16_[7:0] | Sixteenth byte associated to external sensors. Content is consistent with the SLAVEx_CONFIG number of read operation configurations (for external sensors from x=0 to x=3). |  |

### 0x51 — SENSORHUB17_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | SHub17_[7:0] | Seventeenth byte associated to external sensors. Content is consistent with the SLAVEx_CONFIG number of read operation configurations (for external sensors from x=0 to x=3). |  |

### 0x52 — SENSORHUB18_REG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | SHub18_[7:0] | Eighteenth byte associated to external sensors. Content is consistent with the SLAVEx_CONFIG number of read operation configurations (for external sensors from x=0 to x=3). |  |

### 0x53 — FUNC_SRC1

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:6 | (reserved) | Bits read 0 (fixed). |  |
| 5 | TILT_IA | Tilt event detection status. Default value: 0. | 0: tilt event not detected; 1: tilt event detected |
| 4:3 | (reserved) | Bits read 0 (fixed). |  |
| 2 | HI_FAIL | Fail in hard/soft-ironing algorithm. |  |
| 1 | SI_END_OP | Hard/soft-iron calculation status. Default value: 0. | 0: hard/soft-iron calculation not concluded; 1: hard/soft-iron calculation concluded |
| 0 | SENSORHUB_END_OP | Sensor hub communication status. Default value: 0. | 0: sensor hub communication not concluded; 1: sensor hub communication concluded |

### 0x54 — FUNC_SRC2

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | 0 | Reserved (read as 0) |  |
| 6 | SLAVE3_NACK | Set to 1 if Not-acknowledge occurs on slave 3 communication. Default 0 |  |
| 5 | SLAVE2_NACK | Set to 1 if Not-acknowledge occurs on slave 2 communication. Default 0 |  |
| 4 | SLAVE1_NACK | Set to 1 if Not-acknowledge occurs on slave 1 communication. Default 0 |  |
| 3 | SLAVE0_NACK | Set to 1 if Not-acknowledge occurs on slave 0 communication. Default 0 |  |
| 2 | 0 | Reserved (read as 0) |  |
| 1 | 0 | Reserved (read as 0) |  |
| 0 | 0 | Reserved (read as 0) |  |

### 0x58 — TAP_CFG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | INTERRUPTS_ENABLE | Enable basic interrupts (6D/4D, free-fall, wake-up, tap, inactivity). Default 0 | 0: interrupt disabled; 1: interrupt enabled |
| 6:5 | INACT_EN | Enable inactivity function. Default 00 | 00: disabled; 01: accel ODR to 12.5 Hz (low-power), gyro unchanged; 10: accel ODR to 12.5 Hz (low-power), gyro to sleep mode; 11: accel ODR to 12.5 Hz (low-power), gyro to power-down mode |
| 4 | SLOPE_FDS | HPF or SLOPE filter selection on wake-up and Activity/Inactivity functions (refer to Figure 9). Default 0 | 0: SLOPE filter applied; 1: HPF applied |
| 3 | TAP_X_EN | Enable X direction in tap recognition. Default 0 | 0: X direction disabled; 1: X direction enabled |
| 2 | TAP_Y_EN | Enable Y direction in tap recognition. Default 0 | 0: Y direction disabled; 1: Y direction enabled |
| 1 | TAP_Z_EN | Enable Z direction in tap recognition. Default 0 | 0: Z direction disabled; 1: Z direction enabled |
| 0 | LIR | Latched Interrupt. Default 0 | 0: interrupt request not latched; 1: interrupt request latched |

### 0x59 — TAP_THS_6D

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | D4D_EN | 4D orientation detection enable; Z-axis position detection is disabled. Default 0 | 0: enabled; 1: disabled |
| 6:5 | SIXD_THS | Threshold for 4D/6D function (portrait/landscape angle threshold). Default 00 | 00: 80 deg; 01: 70 deg; 10: 60 deg; 11: 50 deg |
| 4:0 | TAP_THS | Threshold for tap recognition. Default 00000. 1 LSb = FS_XL/2^5 |  |

### 0x5A — INT_DUR2

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:4 | DUR | Duration of maximum time gap for double-tap recognition. Default 0000. With double-tap enabled this is the max time between two consecutive detected taps to determine a double tap; default 0000 = 16*ODR_XL time, otherwise 1 LSB = 32*ODR_XL time |  |
| 3:2 | QUIET | Expected quiet time after a tap detection (no overthreshold event allowed). Default 00; default 00 = 2*ODR_XL time, otherwise 1 LSB = 4*ODR_XL time |  |
| 1:0 | SHOCK | Maximum duration of overthreshold event to be recognized as a tap. Default 00; default 00 = 4*ODR_XL time, otherwise 1 LSB = 8*ODR_XL time |  |

### 0x5B — WAKE_UP_THS

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | SINGLE_DOUBLE_TAP | Single/double-tap event enable. Default 0 | 0: only single-tap event enabled; 1: both single and double-tap events enabled |
| 6 | 0 | Reserved (read as 0) |  |
| 5:0 | WK_THS | Threshold for wakeup. Default 000000. 1 LSb = FS_XL/2^6 |  |

### 0x5C — WAKE_UP_DUR

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | FF_DUR5 | Free-fall duration event, MSB. Default 0. Complete free-fall duration configured together with FF_DUR[4:0] in FREE_FALL (5Dh). 1 LSB = 1 ODR_time |  |
| 6:5 | WAKE_DUR | Wake up duration event. Default 00. 1 LSB = 1 ODR_time |  |
| 4 | TIMER_HR | Timestamp register resolution setting (affects TIMESTAMP0/1/2_REG 40h-42h). Default 0 | 0: 1 LSB = 6.4 ms; 1: 1 LSB = 25 us |
| 3:0 | SLEEP_DUR | Duration to go in sleep mode. Default 0000 (= 16 ODR). 1 LSB = 512 ODR |  |

### 0x5D — FREE_FALL

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:3 | FF_DUR | Free-fall duration event, bits [4:0]. Default 0. Complete free-fall duration configured together with FF_DUR5 in WAKE_UP_DUR (5Ch) |  |
| 2:0 | FF_THS | Free-fall threshold setting. Default 000 | 000: 156 mg; 001: 219 mg; 010: 250 mg; 011: 312 mg; 100: 344 mg; 101: 406 mg; 110: 469 mg; 111: 500 mg |

### 0x5E — MD1_CFG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | INT1_INACT_STATE | Routing on INT1 of inactivity mode. Default 0 | 0: inactivity routing on INT1 disabled; 1: enabled |
| 6 | INT1_SINGLE_TAP | Single-tap recognition routing on INT1. Default 0 | 0: single-tap event routing on INT1 disabled; 1: enabled |
| 5 | INT1_WU | Routing of wakeup event on INT1. Default 0 | 0: wakeup event routing on INT1 disabled; 1: enabled |
| 4 | INT1_FF | Routing of free-fall event on INT1. Default 0 | 0: free-fall event routing on INT1 disabled; 1: enabled |
| 3 | INT1_DOUBLE_TAP | Routing of double-tap event on INT1. Default 0 | 0: double-tap event routing on INT1 disabled; 1: enabled |
| 2 | INT1_6D | Routing of 6D event on INT1. Default 0 | 0: 6D event routing on INT1 disabled; 1: enabled |
| 1 | INT1_TILT | Routing of tilt event on INT1. Default 0 | 0: tilt event routing on INT1 disabled; 1: enabled |
| 0 | 0 | Reserved (read as 0) |  |

### 0x5F — MD2_CFG

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | INT2_INACT_STATE | Routing on INT2 of inactivity mode. Default 0 | 0: inactivity routing on INT2 disabled; 1: enabled |
| 6 | INT2_SINGLE_TAP | Single-tap recognition routing on INT2. Default 0 | 0: single-tap event routing on INT2 disabled; 1: enabled |
| 5 | INT2_WU | Routing of wakeup event on INT2. Default 0 | 0: wakeup event routing on INT2 disabled; 1: enabled |
| 4 | INT2_FF | Routing of free-fall event on INT2. Default 0 | 0: free-fall event routing on INT2 disabled; 1: enabled |
| 3 | INT2_DOUBLE_TAP | Routing of double-tap event on INT2. Default 0 | 0: double-tap event routing on INT2 disabled; 1: enabled |
| 2 | INT2_6D | Routing of 6D event on INT2. Default 0 | 0: 6D event routing on INT2 disabled; 1: enabled |
| 1 | INT2_TILT | Routing of tilt event on INT2. Default 0 | 0: tilt event routing on INT2 disabled; 1: enabled |
| 0 | INT2_IRON | Routing of soft-iron/hard-iron algorithm end event on INT2. Default 0 | 0: soft-iron/hard-iron algorithm end event routing on INT2 disabled; 1: enabled |

### 0x60 — MASTER_CMD_CODE

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | MASTER_CMD_CODE | Master command code used for stamping for sensor sync. Default 0 |  |

### 0x61 — SENS_SYNC_SPI_ERROR_CODE

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | ERROR_CODE | Error code used for sensor synchronization. Default 0 |  |

### 0x66 — OUT_MAG_RAW_X_L

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | D[7:0] | X-axis external magnetometer raw value (LSbyte). Read-only |  |

### 0x67 — OUT_MAG_RAW_X_H

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | D[15:8] | X-axis external magnetometer raw value (MSbyte). Read-only |  |

### 0x68 — OUT_MAG_RAW_Y_L

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | D[7:0] | Y-axis external magnetometer raw value (LSbyte). Read-only |  |

### 0x69 — OUT_MAG_RAW_Y_H

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | D[15:8] | Y-axis external magnetometer raw value (MSbyte). Read-only |  |

### 0x6A — OUT_MAG_RAW_Z_L

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | D[7:0] | Z-axis external magnetometer raw value (LSbyte). Read-only |  |

### 0x6B — OUT_MAG_RAW_Z_H

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | D[15:8] | Z-axis external magnetometer raw value (MSbyte). Read-only |  |

### 0x6F — INT_OIS

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | INT2_DRDY_OIS | Enables the OIS chain DRDY on the INT2 pad. This setting has priority over all other INT2 settings. (Primary interface read-only; only Aux SPI can write) |  |
| 6 | LVL2_OIS | Enables level-sensitive latched mode on the OIS chain. Default 0 |  |
| 5 | - | Reserved |  |
| 4 | - | Reserved |  |
| 3 | - | Reserved |  |
| 2 | - | Reserved |  |
| 1 | - | Reserved |  |
| 0 | - | Reserved |  |

### 0x70 — CTRL1_OIS

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | BLE_OIS | Big/Little Endian data selection. Default 0 | 0: output LSbyte at lower register address; 1: output LSbyte at higher register address |
| 6 | LVL1_OIS | Enables level-sensitive trigger mode on OIS chain. Default 0 |  |
| 5 | SIM_OIS | SPI2 3- or 4-wire mode. Default 0 | 0: 4-wire SPI2; 1: 3-wire SPI2 |
| 4 | MODE4_EN | Enables accelerometer OIS chain if OIS_EN_SPI2 = 1. Default 0 | 0: disable; 1: enable |
| 3:2 | FS[1:0]_G_OIS | Gyroscope OIS chain full-scale selection | 00: +/-250 dps; 01: +/-500 dps; 10: +/-1000 dps; 11: +/-2000 dps |
| 1 | FS_125_OIS | Selects gyroscope OIS chain full scale +/-125 dps | 0: FS selected through FS[1:0]_G_OIS; 1: +/-125 dps |
| 0 | OIS_EN_SPI2 | Enables OIS chain data processing for gyro in Mode 3 and Mode 4 (mode4_en=1) and accelerometer data in Mode 4 (mode4_en=1). When the OIS chain is enabled, OIS outputs are available through SPI2 in OUTX_L_G(22h)..OUTZ_H_G(27h) and STATUS_REG/STATUS_SPIAux(1Eh), and LPF1 is dedicated to this chain. Note: DEN mode selection uses LVL1_OIS (CTRL1_OIS) and LVL2_OIS (INT_OIS); 10 = level-sensitive trigger, 11 = level-sensitive latched |  |

### 0x71 — CTRL2_OIS

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | 0 | Must be set to 0 for correct operation of the device |  |
| 6 | 0 | Must be set to 0 for correct operation of the device |  |
| 5 | HPM1_OIS | Gyroscope OIS chain digital HPF cutoff selection, MSB. Default 00 (with HPM0_OIS) | 00: 16 mHz; 01: 65 mHz; 10: 260 mHz; 11: 1.04 Hz |
| 4 | HPM0_OIS | Gyroscope OIS chain digital HPF cutoff selection, LSB. Default 00 (with HPM1_OIS) | 00: 16 mHz; 01: 65 mHz; 10: 260 mHz; 11: 1.04 Hz |
| 3 | 0 | Must be set to 0 for correct operation of the device |  |
| 2 | FTYPE_1_OIS | Gyroscope digital LPF1 filter bandwidth selection, MSB (with FTYPE_0_OIS). At ODR=6.6 kHz: 00=351 Hz/7deg, 01=237 Hz/9deg, 10=173 Hz/11deg, 11=937 Hz/5deg (phase delay @20 Hz) |  |
| 1 | FTYPE_0_OIS | Gyroscope digital LPF1 filter bandwidth selection, LSB (with FTYPE_1_OIS). At ODR=6.6 kHz: 00=351 Hz/7deg, 01=237 Hz/9deg, 10=173 Hz/11deg, 11=937 Hz/5deg (phase delay @20 Hz) |  |
| 0 | HP_EN_OIS | Enables gyroscope OIS chain HPF. Available on the OIS chain only if HP_EN_G in CTRL7_G (16h) is set to 0. HP_EN_OIS selects HPF on the auxiliary SPI chain only if HPF is not already used in the primary interface |  |

### 0x72 — CTRL3_OIS

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7 | DEN_LH_OIS | Polarity of DEN signal on OIS chain | 0: DEN pin active-low; 1: DEN pin active-high |
| 6:5 | FS[1:0]_XL_OIS | Accelerometer OIS channel full-scale selection. Default 00. These bits act only when the accel GP chain is in power-down, otherwise the accel FS is selected from the GP side (but readable also from the OIS side) | 00: +/-2 g; 01: +/-16 g; 10: +/-4 g; 11: +/-8 g |
| 4:3 | FILTER_XL_CONF_OIS[1:0] | Accelerometer OIS channel bandwidth selection. ODR_GP=0 / ODR_GP>=1600 Hz: 00=140 Hz/9.39deg, 01=68.2 Hz/17.6deg, 10=636 Hz/2.96deg, 11=295 Hz/5.12deg. ODR_GP<=800 Hz: 00=128 Hz/11.5deg, 01=66.5 Hz/19.7deg, 10=329 Hz/5.08deg, 11=222 Hz/7.23deg (phase delay @20 Hz) |  |
| 2:1 | ST[1:0]_OIS | Gyroscope OIS chain self-test selection (output variation per Table 220 when self-test enabled and ST_OIS_CLAMPDIS=1). Default 00 | 00: Normal mode; 01: Positive sign self-test; 10: Normal mode; 11: Negative sign self-test |
| 0 | ST_OIS_CLAMPDIS | Gyro OIS chain clamp disable | 0: all gyro OIS chain outputs = 8000h during self-test applied from primary interface; 1: OIS chain self-test outputs as in Table 220 if self-test applied from primary or auxiliary interfaces |

### 0x73 — X_OFS_USR

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | X_OFS_USR[7:0] | Accelerometer X-axis user offset correction expressed in two's complement; internally added to the X-axis acceleration. Weight depends on CTRL6_C(4) bit (USR_OFF_W). Value must be in range [-127, 127] |  |

### 0x74 — Y_OFS_USR

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | Y_OFS_USR[7:0] | Accelerometer Y-axis user offset correction expressed in two's complement; internally added to the Y-axis acceleration. Weight depends on CTRL6_C(4) bit (USR_OFF_W). Value must be in range [-127, 127] |  |

### 0x75 — Z_OFS_USR

| Биты | Поле | Описание | Значения |
|------|------|----------|----------|
| 7:0 | Z_OFS_USR[7:0] | Accelerometer Z-axis user offset correction expressed in two's complement; internally subtracted from the Z-axis acceleration. Weight depends on CTRL6_C(4) bit (USR_OFF_W). Value must be in range [-127, 127] |  |
