// newinc/src/ism_if.h
// Single seam between sensor-config logic (params/telemetry/events/store) and the
// SPI bus. On firmware it forwards to spiReadReg/spiWriteReg; in host tests it is
// implemented by test/fake_ism.cpp over a 128-byte register array.
#pragma once
#include <stdint.h>

uint8_t ismRead(uint8_t reg);
void    ismWrite(uint8_t reg, uint8_t val);
