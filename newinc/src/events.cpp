// newinc/src/events.cpp
// Poll ISM330DLC interrupt-source registers and emit evt lines per wire contract.
// Uses only ism_if.h + ism330dlc_regs.h -> compiles with native g++ (host-testable).
#include "events.h"
#include "ism_if.h"
#include "ism330dlc_regs.h"

static uint32_t g_mask = 0;

void eventsEnable(uint32_t mask) { g_mask = mask; }

// Append a NUL-terminated C string, return pointer to new end (no NUL written).
static char *appS(char *b, const char *s) { while (*s) *b++ = *s++; return b; }

// Append unsigned decimal integer, return pointer to new end.
static char *appI(char *b, uint32_t v) {
    char t[12]; int n = 0;
    if (!v) t[n++] = '0';
    while (v) { t[n++] = static_cast<char>('0' + v % 10); v /= 10; }
    while (n) *b++ = t[--n];
    return b;
}

// Append " ms=<ms>", return pointer to new end.
static char *appMs(char *b, uint32_t ms) { b = appS(b, " ms="); return appI(b, ms); }

void eventsPoll(uint32_t now_ms, ProtoEmit emit) {
    char out[96]; char *b;
    uint8_t wu  = ismRead(ISM_WAKE_UP_SRC);
    uint8_t tap = ismRead(ISM_TAP_SRC);
    uint8_t d6d = ismRead(ISM_D6D_SRC);
    uint8_t fn  = ismRead(ISM_FUNC_SRC1);

    // Free-fall: WAKE_UP_SRC FF_IA = bit 5 (checked before WU_IA; same register)
    if ((g_mask & (1u << EVT_FF)) && (wu & (1 << 5))) {
        b = appS(out, "evt freefall"); b = appMs(b, now_ms); *b = 0; emit(out);
    }
    // Wake-up: WAKE_UP_SRC WU_IA = bit 3; axis: X_WU=bit2 Y_WU=bit1 Z_WU=bit0
    if ((g_mask & (1u << EVT_WAKE)) && (wu & (1 << 3))) {
        b = appS(out, "evt wake axis=");
        *b++ = (wu & (1 << 2)) ? 'x' : (wu & (1 << 1)) ? 'y' : 'z';
        b = appMs(b, now_ms); *b = 0; emit(out);
    }
    // Tap: TAP_SRC TAP_IA = bit 6; DOUBLE_TAP = bit 4; SINGLE_TAP = bit 5
    if ((g_mask & (1u << EVT_TAP)) && (tap & (1 << 6))) {
        b = appS(out, "evt tap kind=");
        b = appS(b, (tap & (1 << 4)) ? "double" : "single");
        b = appMs(b, now_ms); *b = 0; emit(out);
    }
    // 6D orientation: D6D_SRC D6D_IA = bit 6; ZH=bit5(up) ZL=bit4(down) YH=bit3(landscape) XH=bit1(portrait)
    if ((g_mask & (1u << EVT_6D)) && (d6d & (1 << 6))) {
        b = appS(out, "evt 6d face=");
        if      (d6d & (1 << 5)) b = appS(b, "up");
        else if (d6d & (1 << 4)) b = appS(b, "down");
        else if (d6d & (1 << 3)) b = appS(b, "landscape");
        else                     b = appS(b, "portrait");
        b = appMs(b, now_ms); *b = 0; emit(out);
    }
    // Tilt: FUNC_SRC1 TILT_IA = bit 5
    if ((g_mask & (1u << EVT_TILT)) && (fn & (1 << 5))) {
        b = appS(out, "evt tilt"); b = appMs(b, now_ms); *b = 0; emit(out);
    }
}
