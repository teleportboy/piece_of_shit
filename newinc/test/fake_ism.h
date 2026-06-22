// newinc/test/fake_ism.h
#pragma once
#include <stdint.h>

void    fakeIsmReset(void);                  // clear + load reset values, WHO_AM_I=0x6A
void    fakeIsmPreset(uint8_t reg, uint8_t val);
uint8_t fakeIsmPeek(uint8_t reg);
