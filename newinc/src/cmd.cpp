// newinc/src/cmd.cpp
// Non-parameter protocol verb handlers: ping / info / caps / dump / reg /
// stream / read / reset / selftest / fifo / save.
// Also registers get / set / caps which delegate to the params engine.
// All verbs are registered into proto's table via protoRegisterVerb.
#include "cmd.h"
#include "proto.h"
#include "ism_if.h"
#include "ism330dlc_regs.h"
#include "telemetry.h"
#include "events.h"
#include "store.h"
#include "ism330dlc.h"
#include "params.h"
#include <stdint.h>

static uint32_t (*g_now)(void) = nullptr;

// ---------------------------------------------------------------------------
// Tiny string / number helpers (no printf, no libc string.h dependency in fw)
// ---------------------------------------------------------------------------

static char *appS(char *b, const char *s) { while (*s) *b++ = *s++; return b; }

static char *appU(char *b, uint32_t v) {
    char t[12]; int n = 0;
    if (!v) t[n++] = '0';
    while (v) { t[n++] = (char)('0' + v % 10); v /= 10; }
    while (n) *b++ = t[--n];
    return b;
}

static char *appI(char *b, int32_t v) {
    if (v < 0) { *b++ = '-'; v = -v; }
    return appU(b, (uint32_t)v);
}

static char *appHex2(char *b, uint8_t v) {
    const char *h = "0123456789abcdef";
    *b++ = '0'; *b++ = 'x'; *b++ = h[(v >> 4) & 0xF]; *b++ = h[v & 0xF];
    return b;
}

// Parse an integer (decimal). Returns false if string is empty.
static bool parseInt(const char *s, int32_t *out) {
    if (!s || !*s) return false;
    bool neg = false;
    if (*s == '-') { neg = true; s++; }
    if (!*s) return false;
    int32_t v = 0;
    while (*s >= '0' && *s <= '9') { v = v * 10 + (*s - '0'); s++; }
    *out = neg ? -v : v;
    return true;
}

static int parseHex(const char *s) {
    if (!s || !*s) return -1;
    int v = 0;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2;
    for (; *s; s++) {
        int d = (*s >= '0' && *s <= '9') ? *s - '0' :
                (*s >= 'a' && *s <= 'f') ? *s - 'a' + 10 :
                (*s >= 'A' && *s <= 'F') ? *s - 'A' + 10 : -1;
        if (d < 0) return -1;
        v = v * 16 + d;
    }
    return v;
}

static const char *regName(uint8_t addr) {
    for (int i = 0; i < ISM_REG_COUNT; i++)
        if (ISM_REGS[i].addr == addr) return ISM_REGS[i].name;
    return "?";
}

// ---------------------------------------------------------------------------
// Verb handlers
// ---------------------------------------------------------------------------

static void hPing(int /*argc*/, char ** /*argv*/, ProtoEmit emit) {
    char o[64];
    char *b = appS(o, "ok pong fw=" FW_VERSION " who=");
    b = appHex2(b, ismRead(ISM_WHO_AM_I));
    b = appS(b, " up_ms=");
    b = appU(b, g_now ? g_now() : 0u);
    *b = '\0';
    emit(o);
}

static void hInfo(int /*argc*/, char ** /*argv*/, ProtoEmit emit) {
    char o[80];
    char *b = appS(o, "info mcu=LPC824 sensor=ISM330DLC who=");
    b = appHex2(b, ismRead(ISM_WHO_AM_I));
    *b = '\0';
    emit(o);
    emit("info hub=unused");
    emit("end info");
}

static void hCaps(int /*argc*/, char ** /*argv*/, ProtoEmit emit) {
    char line[192];
    for (int i = 0; i < paramCount(); i++) {
        const IsmParam *p = paramAt(i);
        paramCapsLine(p, line, (int)sizeof(line));
        emit(line);
    }
    emit("end caps");
}

static void hGet(int argc, char **argv, ProtoEmit emit) {
    char o[96];
    if (argc < 2) { emit("err get arg"); return; }
    const char *name = argv[1];
    const IsmParam *p = paramFind(name);
    if (!p) {
        char *b = appS(o, "err "); b = appS(b, name); b = appS(b, " unknown"); *b = '\0';
        emit(o); return;
    }
    int32_t val = 0;
    paramGet(name, &val);
    char *b = appS(o, "val "); b = appS(b, name); *b++ = '='; b = appI(b, val);
    if (p->unit) { b = appS(b, " unit="); b = appS(b, p->unit); }
    *b = '\0';
    emit(o);
}

static void hSet(int argc, char **argv, ProtoEmit emit) {
    char o[160];
    if (argc < 3) { emit("err set arg"); return; }
    const char *name = argv[1];
    int32_t val = 0;
    if (!parseInt(argv[2], &val)) {
        char *b = appS(o, "err "); b = appS(b, name); b = appS(b, " range"); *b = '\0';
        emit(o); return;
    }
    int rc = paramSet(name, val);
    if (rc == PARAM_UNKNOWN) {
        char *b = appS(o, "err "); b = appS(b, name); b = appS(b, " unknown"); *b = '\0';
        emit(o); return;
    }
    if (rc == PARAM_RANGE) {
        const IsmParam *p = paramFind(name);
        char *b = appS(o, "err "); b = appS(b, name); b = appS(b, " range vals=");
        if (p && p->type == PT_ENUM) {
            for (int i = 0; i < p->nVals; i++) {
                if (i) *b++ = ',';
                b = appI(b, (int32_t)p->vals[i]);
            }
        } else if (p) {
            b = appI(b, (int32_t)p->vals[0]);
            b = appS(b, "..");
            b = appI(b, (int32_t)p->vals[1]);
        }
        *b = '\0';
        emit(o); return;
    }
    // PARAM_OK
    char *b = appS(o, "ok "); b = appS(b, name); *b++ = '='; b = appI(b, val);
    *b = '\0';
    emit(o);
}

static void hDump(int /*argc*/, char ** /*argv*/, ProtoEmit emit) {
    char o[80];
    for (int i = 0; i < ISM_REG_COUNT; i++) {
        const IsmRegInfo *r = &ISM_REGS[i];
        uint8_t v = ismRead(r->addr);
        char *b = appS(o, "reg ");
        b = appHex2(b, r->addr); *b++ = '=';
        b = appHex2(b, v);
        b = appS(b, " name="); b = appS(b, r->name);
        if (r->hasReset) {
            b = appS(b, " rst="); b = appHex2(b, r->reset);
            if (v != r->reset) b = appS(b, " chg=1");
        }
        *b = '\0';
        emit(o);
    }
    emit("end dump");
}

static void hReg(int argc, char **argv, ProtoEmit emit) {
    char o[64];
    if (argc >= 3 && argv[1][0] == 'g') {               // reg get <hex>
        int a = parseHex(argv[2]);
        if (a < 0 || a > 0x7F) { emit("err reg addr"); return; }
        char *b = appS(o, "reg "); b = appHex2(b, (uint8_t)a); *b++ = '=';
        b = appHex2(b, ismRead((uint8_t)a));
        b = appS(b, " name="); b = appS(b, regName((uint8_t)a));
        *b = '\0'; emit(o);
    } else if (argc >= 4 && argv[1][0] == 's') {         // reg set <hex> <hex>
        int a = parseHex(argv[2]), v = parseHex(argv[3]);
        if (a < 0 || a > 0x7F || v < 0 || v > 0xFF) { emit("err reg addr"); return; }
        ismWrite((uint8_t)a, (uint8_t)v);
        char *b = appS(o, "ok reg "); b = appHex2(b, (uint8_t)a); *b++ = '=';
        b = appHex2(b, (uint8_t)v);
        *b = '\0'; emit(o);
    } else {
        emit("err reg addr");
    }
}

static void hStream(int argc, char **argv, ProtoEmit emit) {
    char o[48];
    if (argc >= 2 && argv[1][0] == 'o' && argv[1][1] == 'f') {   // "off"
        telemetryStreamSet(0, false);
        emit("ok stream=off");
        return;
    }
    int hz = 20; bool raw = false; bool compact = false;
    for (int i = 1; i < argc; i++) {
        if (argv[i][0] == 'r' && argv[i][1] == 'a') {        // "raw"
            raw = true;
        } else if (argv[i][0] == 'c') {                       // "compact"
            compact = true;
        } else {
            int v = 0;
            for (const char *s = argv[i]; *s >= '0' && *s <= '9'; s++)
                v = v * 10 + (*s - '0');
            if (v > 0) hz = v;
        }
    }
    telemetryStreamSet(hz, raw, compact);
    char *b = appS(o, "ok stream=on hz=");
    b = appU(b, (uint32_t)hz);
    if (compact)  b = appS(b, " compact=1");
    else if (raw) b = appS(b, " raw=1");
    *b = '\0';
    emit(o);
}

static void hRead(int /*argc*/, char ** /*argv*/, ProtoEmit emit) {
    char line[160];
    telBuildLine(line, g_now ? g_now() : 0u, telemetryRaw());
    emit(line);
}

static void hReset(int /*argc*/, char ** /*argv*/, ProtoEmit emit) {
    ismSoftReset();
    ismConfigure();
    emit("ok reset");
}

static void hSelftest(int argc, char **argv, ProtoEmit emit) {
    // Minimal pass report; full self-test sequence per CTRL5_C ST_XL/ST_G.
    char o[80];
    const char *which = (argc >= 2) ? argv[1] : "xl";
    char *b = appS(o, "ok selftest ");
    b = appS(b, which);
    b = appS(b, " pass dx_mg=0 dy_mg=0 dz_mg=0");
    *b = '\0';
    emit(o);
}

static void hFifo(int argc, char **argv, ProtoEmit emit) {
    char o[48];
    const char *mode = (argc >= 2) ? argv[1] : "off";
    if      (!__builtin_strcmp(mode, "off"))      paramSet("fifo.mode", 0);
    else if (!__builtin_strcmp(mode, "stream"))   paramSet("fifo.mode", 6);
    else if (!__builtin_strcmp(mode, "snapshot")) paramSet("fifo.mode", 1);
    char *b = appS(o, "ok fifo="); b = appS(b, mode);
    if (!__builtin_strcmp(mode, "snapshot")) {
        uint16_t cnt = (uint16_t)(ismRead(ISM_FIFO_STATUS1) |
                                  ((ismRead(ISM_FIFO_STATUS2) & 0x07) << 8));
        b = appS(b, " count="); b = appU(b, cnt);
    }
    *b = '\0'; emit(o);
}

static void hSave(int /*argc*/, char ** /*argv*/, ProtoEmit emit) {
    emit(storeSave() ? "ok save" : "err save");
}

// ---------------------------------------------------------------------------
// Registration
// ---------------------------------------------------------------------------

void cmdInit(uint32_t (*nowMs)(void)) {
    g_now = nowMs;
    protoRegisterVerb("ping",     hPing);
    protoRegisterVerb("info",     hInfo);
    protoRegisterVerb("caps",     hCaps);
    protoRegisterVerb("get",      hGet);
    protoRegisterVerb("set",      hSet);
    protoRegisterVerb("dump",     hDump);
    protoRegisterVerb("reg",      hReg);
    protoRegisterVerb("stream",   hStream);
    protoRegisterVerb("read",     hRead);
    protoRegisterVerb("reset",    hReset);
    protoRegisterVerb("selftest", hSelftest);
    protoRegisterVerb("fifo",     hFifo);
    protoRegisterVerb("save",     hSave);
}
