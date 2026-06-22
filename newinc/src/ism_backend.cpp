// newinc/src/ism_backend.cpp
// Firmware implementation of ism_if.h: forward to the polled SPI0 driver.
// NOT compiled into host tests (test/fake_ism.cpp provides the same symbols).
#include "ism_if.h"
#include "spi.h"

uint8_t ismRead(uint8_t reg)               { return spiReadReg(reg); }
void    ismWrite(uint8_t reg, uint8_t val) { spiWriteReg(reg, val); }
