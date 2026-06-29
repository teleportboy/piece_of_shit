// newinc/src/telemetry.cpp
// Builds "tel" lines from live ISM330DLC output registers. Decoded by default
// (xl_mg/g_mdps/temp_c); raw int16 LSBs when raw=true (xl=/g=/temp=).
// Uses ONLY ism_if.h, ism330dlc_regs.h, params.h and plain string formatting —
// no logPrintf, no chip.h — so it is fully host-testable with native g++.
#include "telemetry.h"
#include "ism_if.h"
#include "ism330dlc_regs.h"
#include "params.h"

static int  g_hz   = 0;
static bool g_raw  = false;
static bool g_compact = false;
static uint32_t g_last = 0;

bool telemetryStreamOn(void) { return g_hz > 0; }
int  telemetryHz(void)       { return g_hz; }
bool telemetryRaw(void)      { return g_raw; }
bool telemetryCompact(void)  { return g_compact; }
void telemetryStreamSet(int hz, bool raw, bool compact) { g_hz = hz; g_raw = raw; g_compact = compact; g_last = 0; }

static int16_t rd16(uint8_t lo) {
    uint8_t l = ismRead(lo), h = ismRead(static_cast<uint8_t>(lo + 1));
    return static_cast<int16_t>(static_cast<uint16_t>(l) | static_cast<uint16_t>(static_cast<uint16_t>(h) << 8));
}

static char *appS(char *b, const char *s) { while (*s) *b++ = *s++; return b; }

static char *appI(char *b, int32_t v) {
    char t[12]; int n = 0;
    if (v < 0) { *b++ = '-'; v = -v; }
    if (!v) t[n++] = '0';
    while (v) { t[n++] = static_cast<char>('0' + v % 10); v /= 10; }
    while (n) *b++ = t[--n];
    return b;
}

// Accel sensitivity in micro-g/LSB * 1000 (i.e. mg/LSB * 1000) per FS setting:
//   2g -> 0.061 mg/LSB -> scale numerator 61
//   4g -> 0.122 mg/LSB -> 122
//   8g -> 0.244 mg/LSB -> 244
//  16g -> 0.488 mg/LSB -> 488
static int xlScale(void) {
    int32_t fs = 2;
    paramGet("xl.fs", &fs);
    return fs == 16 ? 488 : fs == 8 ? 244 : fs == 4 ? 122 : 61;
}

// Gyro sensitivity in micro-dps/LSB * 100 (i.e. mdps/LSB * 100) per FS setting:
//  125 dps -> 4.375 mdps/LSB -> 4375
//  245/250 dps -> 8.75 mdps/LSB -> 875   (default, also used for legacy 250 label)
//  500 dps -> 17.50 mdps/LSB -> 1750
// 1000 dps -> 35.00 mdps/LSB -> 3500
// 2000 dps -> 70.00 mdps/LSB -> 7000
static int gScale(void) {
    int32_t fs = 250;
    paramGet("g.fs", &fs);
    return fs == 2000 ? 7000 : fs == 1000 ? 3500 : fs == 500 ? 1750 : fs == 125 ? 4375 : 875;
}

int telBuildLine(char *out, uint32_t ms, bool raw, bool compact) {
    char *b = out;

    int16_t t  = rd16(ISM_OUT_TEMP_L);
    int16_t ax = rd16(ISM_OUTX_L_XL), ay = rd16(ISM_OUTY_L_XL), az = rd16(ISM_OUTZ_L_XL);
    int16_t gx = rd16(ISM_OUTX_L_G),  gy = rd16(ISM_OUTY_L_G),  gz = rd16(ISM_OUTZ_L_G);

    if (compact) {
        // "ms ax ay az gx gy gz t" — сырые int16, пробелы, без префиксов/статуса.
        // Всегда все 8 полей (гироскоп включён). Хост (incctl) декодирует.
        b = appI(b, static_cast<int32_t>(ms)); *b++ = ' ';
        b = appI(b, ax); *b++ = ' ';
        b = appI(b, ay); *b++ = ' ';
        b = appI(b, az); *b++ = ' ';
        b = appI(b, gx); *b++ = ' ';
        b = appI(b, gy); *b++ = ' ';
        b = appI(b, gz); *b++ = ' ';
        b = appI(b, static_cast<int32_t>(t));
        *b = '\0';
        return static_cast<int>(b - out);
    }

    b = appS(b, "tel ms=");
    b = appI(b, static_cast<int32_t>(ms));

    int32_t xlOdr = 0, gOdr = 0;
    paramGet("xl.odr", &xlOdr);
    paramGet("g.odr", &gOdr);

    if (raw) {
        if (xlOdr) {
            b = appS(b, " xl=");
            b = appI(b, ax); *b++ = ',';
            b = appI(b, ay); *b++ = ',';
            b = appI(b, az);
        }
        if (gOdr) {
            b = appS(b, " g=");
            b = appI(b, gx); *b++ = ',';
            b = appI(b, gy); *b++ = ',';
            b = appI(b, gz);
        }
        b = appS(b, " temp=");
        b = appI(b, static_cast<int32_t>(t));
    } else {
        if (xlOdr) {
            int s = xlScale();
            b = appS(b, " xl_mg=");
            b = appI(b, static_cast<int32_t>(ax) * s / 1000); *b++ = ',';
            b = appI(b, static_cast<int32_t>(ay) * s / 1000); *b++ = ',';
            b = appI(b, static_cast<int32_t>(az) * s / 1000);
        }
        if (gOdr) {
            int s = gScale();
            b = appS(b, " g_mdps=");
            b = appI(b, static_cast<int32_t>(gx) * s / 100); *b++ = ',';
            b = appI(b, static_cast<int32_t>(gy) * s / 100); *b++ = ',';
            b = appI(b, static_cast<int32_t>(gz) * s / 100);
        }
        // Temperature: 0 LSB = 25 °C, sensitivity = 1/256 °C/LSB
        // tc100 = integer hundredths of °C
        int32_t tc100 = 2500 + static_cast<int32_t>(t) * 100 / 256;
        int tw = static_cast<int>(tc100 / 100);
        int tf = static_cast<int>(tc100 % 100);
        if (tf < 0) tf = -tf;
        b = appS(b, " temp_c=");
        b = appI(b, tw);
        *b++ = '.';
        if (tf < 10) *b++ = '0';
        b = appI(b, tf);
    }

    uint8_t st = ismRead(ISM_STATUS_REG);
    b = appS(b, " st=0x");
    static const char hx[] = "0123456789abcdef";
    *b++ = hx[(st >> 4) & 0xF];
    *b++ = hx[st & 0xF];
    *b = '\0';
    return static_cast<int>(b - out);
}

void telemetryPoll(uint32_t now_ms, ProtoEmit emit) {
    if (g_hz <= 0) return;
    uint32_t period = 1000u / static_cast<uint32_t>(g_hz);
    if (period == 0) period = 1;
    if (g_last != 0 && (now_ms - g_last) < period) return;
    g_last = now_ms;
    char line[160];
    telBuildLine(line, now_ms, g_raw, g_compact);
    emit(line);
}
