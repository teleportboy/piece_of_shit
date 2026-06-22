// ISM330DLC bring-up driver: probe, reset, configure, dump-all-registers, live data.
#pragma once
#include <stdint.h>

uint8_t ismWhoAmI(void);
bool    ismProbe(void);              // true if WHO_AM_I == 0x6A
void    ismSoftReset(void);
void    ismConfigure(void);          // XL 104 Hz +-2 g, G 104 Hz +-250 dps, BDU, IF_INC, I2C off
void    ismDumpAllRegisters(void);   // read every register and log addr/value/reset
void    ismPrintLiveData(void);      // burst-read temp+gyro+accel, log raw + decoded
