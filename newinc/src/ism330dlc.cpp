#include "ism330dlc.h"
#include "ism330dlc_regs.h"
#include "spi.h"
#include "log.h"

// CTRL3_C bits
#define C3_SW_RESET (1u << 0)
#define C3_IF_INC   (1u << 2)
#define C3_BDU      (1u << 6)
// CTRL4_C bits
#define C4_I2C_DISABLE (1u << 2)
// Configuration values
#define XL_104HZ_2G    0x40   // ODR_XL=0100 (104 Hz), FS_XL=00 (+-2 g)
#define G_104HZ_250DPS 0x40   // ODR_G=0100 (104 Hz), FS_G=00 (+-250 dps)

#define WHO_AM_I_EXPECTED 0x6A

uint8_t ismWhoAmI(void) {
    return spiReadReg(ISM_WHO_AM_I);
}

bool ismProbe(void) {
    return ismWhoAmI() == WHO_AM_I_EXPECTED;
}

void ismSoftReset(void) {
    spiWriteReg(ISM_CTRL3_C, C3_SW_RESET);
    // SW_RESET self-clears when the reset is done; bounded poll
    for (int i = 0; i < 2000; i++) {
        if (!(spiReadReg(ISM_CTRL3_C) & C3_SW_RESET)) break;
    }
}

void ismConfigure(void) {
    spiWriteReg(ISM_CTRL3_C, C3_BDU | C3_IF_INC);   // 0x44: block-data-update + auto-increment
    spiWriteReg(ISM_CTRL4_C, C4_I2C_DISABLE);       // 0x04: SPI-only (disable I2C)
    spiWriteReg(ISM_CTRL1_XL, XL_104HZ_2G);         // accelerometer on
    spiWriteReg(ISM_CTRL2_G,  G_104HZ_250DPS);      // gyroscope on
}

void ismDumpAllRegisters(void) {
    logPrintf("--- ISM330DLC register dump (%d regs) ---\r\n", ISM_REG_COUNT);
    for (int i = 0; i < ISM_REG_COUNT; i++) {
        const IsmRegInfo *r = &ISM_REGS[i];
        uint8_t v = spiReadReg(r->addr);
        if (r->hasReset) {
            logPrintf("  [0x%02x] = 0x%02x  %s  (rst 0x%02x)%s\r\n",
                      r->addr, v, r->name, r->reset, (v != r->reset) ? "  CHG" : "");
        } else {
            logPrintf("  [0x%02x] = 0x%02x  %s\r\n", r->addr, v, r->name);
        }
    }
}

void ismPrintLiveData(void) {
    uint8_t b[14];
    // 0x20..0x2D = OUT_TEMP, OUTX/Y/Z_G, OUTX/Y/Z_XL  (auto-increment burst read)
    spiReadRegs(ISM_OUT_TEMP_L, b, 14);
    int16_t t  = static_cast<int16_t>(b[0]  | (b[1]  << 8));
    int16_t gx = static_cast<int16_t>(b[2]  | (b[3]  << 8));
    int16_t gy = static_cast<int16_t>(b[4]  | (b[5]  << 8));
    int16_t gz = static_cast<int16_t>(b[6]  | (b[7]  << 8));
    int16_t ax = static_cast<int16_t>(b[8]  | (b[9]  << 8));
    int16_t ay = static_cast<int16_t>(b[10] | (b[11] << 8));
    int16_t az = static_cast<int16_t>(b[12] | (b[13] << 8));
    uint8_t st = spiReadReg(ISM_STATUS_REG);

    // Decode (FS: accel +-2 g = 0.061 mg/LSB; gyro +-250 dps = 8.75 mdps/LSB; temp 256 LSB/C, 0 = 25 C)
    int axm = static_cast<int>(ax) * 61 / 1000;
    int aym = static_cast<int>(ay) * 61 / 1000;
    int azm = static_cast<int>(az) * 61 / 1000;
    int gxd = static_cast<int>(gx) * 875 / 100;
    int gyd = static_cast<int>(gy) * 875 / 100;
    int gzd = static_cast<int>(gz) * 875 / 100;
    int tc100 = 2500 + static_cast<int>(t) * 100 / 256;
    int tw = tc100 / 100;
    int tf = tc100 % 100; if (tf < 0) tf = -tf;

    logPrintf("STATUS=0x%02x [%c%c%c]  XL_mg x=%d y=%d z=%d  G_mdps x=%d y=%d z=%d  T=%d.%02d C\r\n",
              st, (st & 1) ? 'X' : '.', (st & 2) ? 'G' : '.', (st & 4) ? 'T' : '.',
              axm, aym, azm, gxd, gyd, gzd, tw, tf);
    logPrintf("  raw  XL x=%d y=%d z=%d  G x=%d y=%d z=%d  T=%d\r\n",
              ax, ay, az, gx, gy, gz, t);
}
