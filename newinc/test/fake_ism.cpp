// newinc/test/fake_ism.cpp
// Host implementation of ism_if.h backed by a 128-byte register array.
// On reset, registers with a datasheet reset value (ISM_REGS[].hasReset) are
// loaded from that value; WHO_AM_I is forced to 0x6A.
#include "ism_if.h"
#include "ism330dlc_regs.h"
#include "fake_ism.h"

static uint8_t g_regs[128];

void fakeIsmReset(void) {
    for (int i = 0; i < 128; i++) g_regs[i] = 0;
    for (int i = 0; i < ISM_REG_COUNT; i++) {
        const IsmRegInfo *r = &ISM_REGS[i];
        if (r->hasReset) g_regs[r->addr & 0x7F] = r->reset;
    }
    g_regs[ISM_WHO_AM_I] = 0x6A;
}

void    fakeIsmPreset(uint8_t reg, uint8_t val) { g_regs[reg & 0x7F] = val; }
uint8_t fakeIsmPeek(uint8_t reg)                { return g_regs[reg & 0x7F]; }

uint8_t ismRead(uint8_t reg)               { return g_regs[reg & 0x7F]; }
void    ismWrite(uint8_t reg, uint8_t val) { g_regs[reg & 0x7F] = val; }
