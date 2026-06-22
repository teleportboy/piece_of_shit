// Polled SPI0 master for the ISM330DLC (4-wire, Mode 3, HW SSEL0).
#pragma once
#include <stdint.h>

void    spiInit(void);
void    spiReadRegs(uint8_t reg, uint8_t *buf, int n);  // burst read n bytes starting at reg
uint8_t spiReadReg(uint8_t reg);
void    spiWriteReg(uint8_t reg, uint8_t val);
