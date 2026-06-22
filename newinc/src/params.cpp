// newinc/src/params.cpp
#include "params.h"
#include "ism_if.h"
#include "ism330dlc_regs.h"

// Table schema: {name, group, use, addr, mask, shift, type, access, unit,
//                nVals, {user vals...}, {raw codes...}}.
// Each entry maps a firmware param name to a register bitfield per
// docs/ISM330DLC_registers.md. See the firmware param namespace in the
// wire-protocol contract (PROTOCOL.md).
static const IsmParam PARAMS[] = {
    // accel ODR: CTRL1_XL[7:4]; 0=off, then per Table 52
    { "xl.odr", PG_ACCEL, PU_CORE, ISM_CTRL1_XL, 0xF0, 4, PT_ENUM, PA_RW, "Hz",
      11, {0,12,26,52,104,208,416,833,1660,3330,6660},
          {0x0,0x1,0x2,0x3,0x4,0x5,0x6,0x7,0x8,0x9,0xA} },
    // accel FS: CTRL1_XL[3:2]; note non-monotonic 00=2g,01=16g,10=4g,11=8g
    { "xl.fs", PG_ACCEL, PU_CORE, ISM_CTRL1_XL, 0x0C, 2, PT_ENUM, PA_RW, "g",
      4, {2,4,8,16}, {0x0,0x2,0x3,0x1} },
    // accel LPF2 enable: CTRL8_XL bit7 (LPF2_XL_EN)
    { "xl.lpf2", PG_ACCEL, PU_USEFUL, ISM_CTRL8_XL, 0x80, 7, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
    // accel LPF2/HPF cutoff: CTRL8_XL[6:5] HPCF_XL[1:0]
    { "xl.hpcf", PG_ACCEL, PU_SITUATIONAL, ISM_CTRL8_XL, 0x60, 5, PT_ENUM, PA_RW, nullptr,
      4, {0,1,2,3}, {0x0,0x1,0x2,0x3} },
    // accel power mode: CTRL6_C[4] (high-perf disable -> low-power)
    { "xl.mode", PG_ACCEL, PU_USEFUL, ISM_CTRL6_C, 0x10, 4, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
    // gyro ODR: CTRL2_G[7:4]; per Table 55
    { "g.odr", PG_GYRO, PU_CORE, ISM_CTRL2_G, 0xF0, 4, PT_ENUM, PA_RW, "Hz",
      11, {0,12,26,52,104,208,416,833,1660,3330,6660},
          {0x0,0x1,0x2,0x3,0x4,0x5,0x6,0x7,0x8,0x9,0xA} },
    // gyro FS: CTRL2_G[3:2]; 00=250,01=500,10=1000,11=2000 dps
    { "g.fs", PG_GYRO, PU_CORE, ISM_CTRL2_G, 0x0C, 2, PT_ENUM, PA_RW, "dps",
      4, {250,500,1000,2000}, {0x0,0x1,0x2,0x3} },
    // gyro power mode: CTRL7_G[7] (high-perf disable -> low-power)
    { "g.mode", PG_GYRO, PU_USEFUL, ISM_CTRL7_G, 0x80, 7, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
    // gyro LPF bandwidth: CTRL6_C[1:0] FTYPE[1:0] (enabled via CTRL4_C LPF1_SEL_G)
    { "g.lpf", PG_GYRO, PU_SITUATIONAL, ISM_CTRL6_C, 0x03, 0, PT_ENUM, PA_RW, nullptr,
      4, {0,1,2,3}, {0x0,0x1,0x2,0x3} },
    // gyro HPF enable: CTRL7_G[6]
    { "g.hpf", PG_GYRO, PU_SITUATIONAL, ISM_CTRL7_G, 0x40, 6, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
    // gyro HPF cutoff: CTRL7_G[5:4]; 00=16mHz,01=65mHz,10=260mHz,11=1.04Hz
    { "g.hpcut", PG_GYRO, PU_SITUATIONAL, ISM_CTRL7_G, 0x30, 4, PT_ENUM, PA_RW, nullptr,
      4, {0,1,2,3}, {0x0,0x1,0x2,0x3} },
    // block-data-update: CTRL3_C bit6
    { "bdu", PG_COMMON, PU_USEFUL, ISM_CTRL3_C, 0x40, 6, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
    // IF_INC (auto-increment): CTRL3_C bit2
    { "ifinc", PG_COMMON, PU_NICHE, ISM_CTRL3_C, 0x04, 2, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
    // FIFO mode: FIFO_CTRL5[2:0]
    { "fifo.mode", PG_FIFO, PU_USEFUL, ISM_FIFO_CTRL5, 0x07, 0, PT_ENUM, PA_RW, nullptr,
      5, {0,1,3,4,6}, {0x0,0x1,0x3,0x4,0x6} },
    // FIFO ODR: FIFO_CTRL5[6:3]
    { "fifo.odr", PG_FIFO, PU_USEFUL, ISM_FIFO_CTRL5, 0x78, 3, PT_ENUM, PA_RW, "Hz",
      8, {0,12,26,52,104,208,416,833}, {0x0,0x1,0x2,0x3,0x4,0x5,0x6,0x7} },
    // FIFO watermark: FIFO_CTRL1[7:0] (8 LSBs of 11-bit threshold)
    { "fifo.watermark", PG_FIFO, PU_USEFUL, ISM_FIFO_CTRL1, 0xFF, 0, PT_INT, PA_RW, nullptr,
      -1, {0,255}, {0} },
    // FIFO XL decimation: FIFO_CTRL3[2:0]
    { "fifo.dec_xl", PG_FIFO, PU_SITUATIONAL, ISM_FIFO_CTRL3, 0x07, 0, PT_ENUM, PA_RW, nullptr,
      8, {0,1,2,3,4,8,16,32}, {0x0,0x1,0x2,0x3,0x4,0x5,0x6,0x7} },
    // FIFO G decimation: FIFO_CTRL3[5:3]
    { "fifo.dec_g", PG_FIFO, PU_SITUATIONAL, ISM_FIFO_CTRL3, 0x38, 3, PT_ENUM, PA_RW, nullptr,
      8, {0,1,2,3,4,8,16,32}, {0x0,0x1,0x2,0x3,0x4,0x5,0x6,0x7} },
    // FIFO temp storage: FIFO_CTRL2 bit3 (FIFO_TEMP_EN)
    { "fifo.temp", PG_FIFO, PU_NICHE, ISM_FIFO_CTRL2, 0x08, 3, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
    // tap (interrupt) enable: TAP_CFG bit7 (INTERRUPTS_ENABLE — enables 6D/4D/ff/wu/tap/inact)
    { "tap.en", PG_TAP, PU_USEFUL, ISM_TAP_CFG, 0x80, 7, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
    // tap threshold: TAP_THS_6D[4:0]
    { "tap.ths", PG_TAP, PU_USEFUL, ISM_TAP_THS_6D, 0x1F, 0, PT_INT, PA_RW, nullptr,
      -1, {0,31}, {0} },
    // tap axes: TAP_CFG[3:1] (enable XYZ independently)
    { "tap.axes", PG_TAP, PU_SITUATIONAL, ISM_TAP_CFG, 0x0E, 1, PT_INT, PA_RW, nullptr,
      -1, {0,7}, {0} },
    // double-tap enable: TAP_CFG bit7
    { "tap.double", PG_TAP, PU_USEFUL, ISM_TAP_CFG, 0x80, 7, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
    // wake-up threshold: WAKE_UP_THS[5:0]
    { "wake.ths", PG_WAKE, PU_USEFUL, ISM_WAKE_UP_THS, 0x3F, 0, PT_INT, PA_RW, nullptr,
      -1, {0,63}, {0} },
    // wake-up duration: WAKE_UP_DUR[5:4]
    { "wake.dur", PG_WAKE, PU_USEFUL, ISM_WAKE_UP_DUR, 0x60, 5, PT_INT, PA_RW, nullptr,
      -1, {0,3}, {0} },
    // inactivity enable: TAP_CFG[6:5] INACT_EN[1:0]; 00=off,01=XL LP,10=XL LP+gyro sleep,11=XL LP+gyro PD
    { "inact.en", PG_WAKE, PU_SITUATIONAL, ISM_TAP_CFG, 0x60, 5, PT_ENUM, PA_RW, nullptr,
      4, {0,1,2,3}, {0x0,0x1,0x2,0x3} },
    // freefall threshold: FREE_FALL[2:0]; coded per Table 369
    { "ff.ths", PG_FF, PU_USEFUL, ISM_FREE_FALL, 0x07, 0, PT_ENUM, PA_RW, "mg",
      8, {156,219,250,312,344,406,469,500}, {0x0,0x1,0x2,0x3,0x4,0x5,0x6,0x7} },
    // freefall duration: FREE_FALL[7:3] (5 bits)
    { "ff.dur", PG_FF, PU_USEFUL, ISM_FREE_FALL, 0xF8, 3, PT_INT, PA_RW, nullptr,
      -1, {0,31}, {0} },
    // tilt enable: CTRL10_C bit3 (TILT_EN)
    { "tilt.en", PG_TILT, PU_USEFUL, ISM_CTRL10_C, 0x08, 3, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
    // 6D orientation threshold: TAP_THS_6D[6:5]
    { "orient.ths", PG_TILT, PU_SITUATIONAL, ISM_TAP_THS_6D, 0x60, 5, PT_ENUM, PA_RW, "deg",
      4, {80,70,60,50}, {0x0,0x1,0x2,0x3} },
    // 4D detection enable: TAP_THS_6D bit7
    { "orient.4d", PG_TILT, PU_SITUATIONAL, ISM_TAP_THS_6D, 0x80, 7, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
    // user offset X: X_OFS_USR (0x73), signed int8 in half-mg steps
    { "offset.x", PG_OFFSET, PU_USEFUL, ISM_X_OFS_USR, 0xFF, 0, PT_INT, PA_RW, "mg",
      -1, {-127,127}, {0} },
    // user offset Y: Y_OFS_USR (0x74)
    { "offset.y", PG_OFFSET, PU_USEFUL, ISM_Y_OFS_USR, 0xFF, 0, PT_INT, PA_RW, "mg",
      -1, {-127,127}, {0} },
    // user offset Z: Z_OFS_USR (0x75)
    { "offset.z", PG_OFFSET, PU_USEFUL, ISM_Z_OFS_USR, 0xFF, 0, PT_INT, PA_RW, "mg",
      -1, {-127,127}, {0} },
    // user offset weight: CTRL6_C bit4 (0=2^-10 g/LSB, 1=2^-6 g/LSB)
    { "offset.weight", PG_OFFSET, PU_SITUATIONAL, ISM_CTRL6_C, 0x08, 3, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
    // INT1 XL data-ready: INT1_CTRL bit0
    { "int1.drdy_xl", PG_INT, PU_USEFUL, ISM_INT1_CTRL, 0x01, 0, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
    // INT1 G data-ready: INT1_CTRL bit1
    { "int1.drdy_g", PG_INT, PU_USEFUL, ISM_INT1_CTRL, 0x02, 1, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
    // INT1 FIFO threshold: INT1_CTRL bit3
    { "int1.fth", PG_INT, PU_USEFUL, ISM_INT1_CTRL, 0x08, 3, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
    // INT1 wake-up: MD1_CFG bit5
    { "int1.wake", PG_INT, PU_USEFUL, ISM_MD1_CFG, 0x20, 5, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
    // INT1 tap: MD1_CFG bit6 (double) + MD1_CFG bit5 (single)
    { "int1.tap", PG_INT, PU_USEFUL, ISM_MD1_CFG, 0x40, 6, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
    // INT1 freefall: MD1_CFG bit4
    { "int1.ff", PG_INT, PU_USEFUL, ISM_MD1_CFG, 0x10, 4, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
    // INT1 6D orientation: MD1_CFG bit2
    { "int1.6d", PG_INT, PU_SITUATIONAL, ISM_MD1_CFG, 0x04, 2, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
    // INT1 tilt: MD1_CFG bit1
    { "int1.tilt", PG_INT, PU_SITUATIONAL, ISM_MD1_CFG, 0x02, 1, PT_BOOL, PA_RW, nullptr,
      -1, {0,0}, {0} },
};
#define PARAM_N ((int)(sizeof(PARAMS)/sizeof(PARAMS[0])))

static int strEq(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

const IsmParam *paramFind(const char *name) {
    for (int i = 0; i < PARAM_N; i++)
        if (strEq(PARAMS[i].name, name)) return &PARAMS[i];
    return nullptr;
}
int             paramCount(void)      { return PARAM_N; }
const IsmParam *paramAt(int i)        { return &PARAMS[i]; }

// enum: user value -> raw code (returns -1 if not a member)
static int enumUserToCode(const IsmParam *p, int32_t v) {
    for (int i = 0; i < p->nVals; i++) if (p->vals[i] == v) return p->code[i];
    return -1;
}
// enum: raw code -> user value (returns first match, else -1)
static int enumCodeToUser(const IsmParam *p, int code) {
    for (int i = 0; i < p->nVals; i++) if (p->code[i] == code) return p->vals[i];
    return -1;
}

bool paramGet(const char *name, int32_t *out) {
    const IsmParam *p = paramFind(name);
    if (!p) return false;
    uint8_t field = (ismRead(p->addr) & p->mask) >> p->shift;
    if (p->type == PT_ENUM) *out = enumCodeToUser(p, field);
    else if (p->type == PT_BOOL) *out = field ? 1 : 0;
    else *out = (int8_t)(field << p->shift);   // PT_INT signed (offset.*)
    return true;
}

int paramSet(const char *name, int32_t val) {
    const IsmParam *p = paramFind(name);
    if (!p) return PARAM_UNKNOWN;
    int code;
    if (p->type == PT_ENUM) {
        code = enumUserToCode(p, val);
        if (code < 0) return PARAM_RANGE;
    } else if (p->type == PT_BOOL) {
        if (val != 0 && val != 1) return PARAM_RANGE;
        code = val;
    } else { // PT_INT: vals[0]=min, vals[1]=max
        if (val < p->vals[0] || val > p->vals[1]) return PARAM_RANGE;
        code = ((uint8_t)(int8_t)val) >> p->shift;
    }
    uint8_t r = ismRead(p->addr);
    r = (uint8_t)((r & ~p->mask) | ((code << p->shift) & p->mask));
    ismWrite(p->addr, r);
    return PARAM_OK;
}

void paramList(void (*cb)(const IsmParam *, void *), void *ctx) {
    for (int i = 0; i < PARAM_N; i++) cb(&PARAMS[i], ctx);
}

// --- caps line: "cap name=.. kind=param group=.. use=.. access=.. type=.. [unit=..] vals=..|min=..max=.." ---
static const char *GROUP_S[] = { "accel","gyro","common","fifo","tap","wake","ff","tilt","offset","int" };
static const char *USE_S[]   = { "core","useful","situational","niche" };
static const char *TYPE_S[]  = { "enum","int","bool" };

static int appendStr(char *b, int p, int cap, const char *s) {
    while (*s && p < cap - 1) b[p++] = *s++;
    return p;
}
static int appendInt(char *b, int p, int cap, int32_t v) {
    char t[12]; int n = 0;
    if (v < 0) { if (p < cap - 1) b[p++] = '-'; v = -v; }
    if (v == 0) t[n++] = '0';
    while (v) { t[n++] = (char)('0' + v % 10); v /= 10; }
    while (n && p < cap - 1) b[p++] = t[--n];
    return p;
}

int paramCapsLine(const IsmParam *p, char *buf, int cap) {
    int n = 0;
    n = appendStr(buf, n, cap, "cap name=");
    n = appendStr(buf, n, cap, p->name);
    n = appendStr(buf, n, cap, " kind=param group=");
    n = appendStr(buf, n, cap, GROUP_S[p->group]);
    n = appendStr(buf, n, cap, " use=");
    n = appendStr(buf, n, cap, USE_S[p->use]);
    n = appendStr(buf, n, cap, p->access == PA_RW ? " access=rw" : " access=r");
    n = appendStr(buf, n, cap, " type=");
    n = appendStr(buf, n, cap, TYPE_S[p->type]);
    if (p->unit) { n = appendStr(buf, n, cap, " unit="); n = appendStr(buf, n, cap, p->unit); }
    if (p->type == PT_ENUM) {
        n = appendStr(buf, n, cap, " vals=");
        for (int i = 0; i < p->nVals; i++) {
            if (i) buf[n++] = ',';
            n = appendInt(buf, n, cap, p->vals[i]);
        }
    } else if (p->type == PT_INT) {
        n = appendStr(buf, n, cap, " min="); n = appendInt(buf, n, cap, p->vals[0]);
        n = appendStr(buf, n, cap, " max="); n = appendInt(buf, n, cap, p->vals[1]);
    }
    buf[n] = '\0';
    return n;
}
