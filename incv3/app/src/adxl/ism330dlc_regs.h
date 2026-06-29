#ifndef ISM330DLC_REGS_H
#define ISM330DLC_REGS_H

#include <stdint.h>

//==========================================================================
// ISM330DLC register map (accelerometer-only usage, gyro NOT used yet)
//
// SPI protocol differs from ADXL363:
//   ADXL363: 2-byte command  [0x0B read | 0x0A write][addr]
//   ISM330 : 1-byte command  [bit7 = RW (1=read, 0=write) | addr6:0]
//            burst read uses automatic address increment.
//==========================================================================


//--------------------------------------------------------------------------
// Registers
//--------------------------------------------------------------------------
enum IsmRegisters {
    ISM_WHO_AM_I    = 0x0F,     // device id, fixed value 0x6A
    ISM_INT1_CTRL   = 0x0D,     // INT1 pin control (e.g. DRDY routing)
    ISM_CTRL1_XL    = 0x10,     // accel: ODR[7:4], FS[3:2], analog BW / LPF1 BW
    ISM_CTRL2_G     = 0x11,     // gyro:  ODR[7:4], FS[3:2] (unused for now)
    ISM_CTRL3_C     = 0x12,     // common: BOOT, BDU, IF_INC, SW_RESET, ...
    ISM_CTRL4_C     = 0x13,     // common: misc control
    ISM_STATUS_REG  = 0x1E,     // TDA[2] GDA[1] XLDA[0] data-ready flags
    ISM_OUT_TEMP_L  = 0x20,     // temperature low byte  (OUT_TEMP_H = 0x21)
    ISM_OUTX_L_G    = 0x22,     // gyro  X low byte  (burst base, unused for now)
    ISM_OUTX_L_XL   = 0x28,     // accel X low byte  (burst base: X/Y/Z = 6 bytes)
};

// WHO_AM_I expected value
#define ISM330_WHO_AM_I_VALUE 0x6A


//--------------------------------------------------------------------------
// SPI command-byte builders (1-byte command form)
//   ISM_RD : bit7=1 -> read,  burst auto-increments address
//   ISM_WR : bit7=0 -> write
//--------------------------------------------------------------------------
#define ISM_RD(addr) (static_cast<uint8_t>(0x80 | (addr)))
#define ISM_WR(addr) (static_cast<uint8_t>((addr) & 0x7F))


//--------------------------------------------------------------------------
// CTRL1_XL ODR field (bits [7:4]).
// Returns the register value already shifted into [7:4].
//   12.5Hz->0x1, 26->0x2, 52->0x3, 104->0x4, 208->0x5, 416->0x6
// Mapping is by ascending requested frequency (Hz).
//--------------------------------------------------------------------------
constexpr inline uint8_t ism330OdrConvert(int freqHz)
{
    return static_cast<uint8_t>((freqHz < 19  ? 0x1 :   // 12.5 Hz
                                 freqHz < 39  ? 0x2 :   // 26   Hz
                                 freqHz < 78  ? 0x3 :   // 52   Hz
                                 freqHz < 156 ? 0x4 :   // 104  Hz
                                 freqHz < 312 ? 0x5 :   // 208  Hz
                                                0x6)    // 416  Hz
                                << 4);
}


//--------------------------------------------------------------------------
// CTRL1_XL full-scale field (bits [3:2]).
// NOTE: the ISM330DLC accel FS encoding is NON-LINEAR:
//   +-2g  -> 0b00 -> 0x00
//   +-4g  -> 0b10 -> 0x08
//   +-8g  -> 0b11 -> 0x0C
//   +-16g -> 0b01 -> 0x04
// Returns the value already positioned in bits [3:2].
//--------------------------------------------------------------------------
constexpr inline uint8_t ism330RangeConvert(int g)
{
    return static_cast<uint8_t>(g <= 2  ? 0x00 :
                                g <= 4  ? 0x08 :
                                g <= 8  ? 0x0C :
                                          0x04);   // 16g
}


#endif // ISM330DLC_REGS_H
