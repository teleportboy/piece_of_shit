// newinc/test/test_proto.cpp
// Host unit tests for the proto line dispatcher.
// Local dummy verb handlers are registered here for "ping", "get", "set" so that
// proto.cpp stays free of params/telemetry/events dependencies.
// The real handlers are registered by cmd.cpp (Task A8) on the device.
#include "test_main.h"
#include "proto.h"
#include "fake_ism.h"
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

static char g_out[16][96];
static int  g_outN;
static void capEmit(const char *s) { strncpy(g_out[g_outN], s, 95); g_out[g_outN++][95] = 0; }
static void capReset(void) { g_outN = 0; }

// ---------------------------------------------------------------------------
// Local dummy verb stubs (simulate a minimal param table for xl.odr only)
// ---------------------------------------------------------------------------

static int32_t g_xlOdr = 0;   // in-memory fake param value

static void pingStub(int /*argc*/, char ** /*argv*/, ProtoEmit emit) {
    emit("ok pong fw=1.0 who=0x6a up_ms=0");
}

// Minimal enum table for xl.odr (matches the real params table in A2)
static const int32_t XL_ODR_VALS[] = {0,12,26,52,104,208,416,833,1660,3330,6660};
static const int XL_ODR_N = 11;

static bool xlOdrValid(int32_t v) {
    for (int i = 0; i < XL_ODR_N; i++) if (XL_ODR_VALS[i] == v) return true;
    return false;
}

// Local helper: build comma-separated vals list
static void buildXlOdrVals(char *out, int cap) {
    int n = 0;
    for (int i = 0; i < XL_ODR_N; i++) {
        if (i && n < cap - 2) out[n++] = ',';
        int written = snprintf(out + n, (size_t)(cap - n), "%d", (int)XL_ODR_VALS[i]);
        if (written > 0) n += written;
    }
    out[n < cap ? n : cap - 1] = '\0';
}

static void getStub(int argc, char **argv, ProtoEmit emit) {
    char out[96];
    if (argc < 2) { emit("err get arg"); return; }
    if (strcmp(argv[1], "xl.odr") == 0) {
        snprintf(out, sizeof(out), "val xl.odr=%d unit=Hz", (int)g_xlOdr);
        emit(out);
        return;
    }
    snprintf(out, sizeof(out), "err %s unknown", argv[1]);
    emit(out);
}

static void setStub(int argc, char **argv, ProtoEmit emit) {
    char out[160];
    if (argc < 3) { emit("err set arg"); return; }
    if (strcmp(argv[1], "xl.odr") == 0) {
        int32_t v = (int32_t)atoi(argv[2]);
        if (!xlOdrValid(v)) {
            char vals[120];
            buildXlOdrVals(vals, sizeof(vals));
            snprintf(out, sizeof(out), "err xl.odr range vals=%s", vals);
            emit(out);
            return;
        }
        g_xlOdr = v;
        snprintf(out, sizeof(out), "ok xl.odr=%d", (int)v);
        emit(out);
        return;
    }
    snprintf(out, sizeof(out), "err %s unknown", argv[1]);
    emit(out);
}

// ---------------------------------------------------------------------------

void testProto(void) {
    fakeIsmReset();
    g_xlOdr = 0;

    // Register local dummy handlers — these stand in for cmd.cpp (A8)
    protoRegisterVerb("ping", pingStub);
    protoRegisterVerb("get",  getStub);
    protoRegisterVerb("set",  setStub);

    // ping -> ok pong fw=... who=0x6a
    capReset();
    char l1[] = "ping";
    protoLine(l1, capEmit);
    CHECK_EQ(g_outN, 1);
    CHECK(strncmp(g_out[0], "ok pong fw=", 11) == 0);
    CHECK(strstr(g_out[0], "who=0x6a") != 0);

    // set xl.odr 104 -> ok xl.odr=104
    capReset();
    char l2[] = "set xl.odr 104";
    protoLine(l2, capEmit);
    CHECK_EQ(g_outN, 1);
    CHECK_STR(g_out[0], "ok xl.odr=104");

    // get xl.odr -> val xl.odr=104 unit=Hz
    capReset();
    char l3[] = "get xl.odr";
    protoLine(l3, capEmit);
    CHECK_STR(g_out[0], "val xl.odr=104 unit=Hz");

    // set xl.odr 999 -> range error with vals list
    capReset();
    char l4[] = "set xl.odr 999";
    protoLine(l4, capEmit);
    CHECK_STR(g_out[0], "err xl.odr range vals=0,12,26,52,104,208,416,833,1660,3330,6660");

    // unknown verb -> err unknown verb=frobnicate
    capReset();
    char l5[] = "frobnicate now";
    protoLine(l5, capEmit);
    CHECK_STR(g_out[0], "err unknown verb=frobnicate");

    // get bogus param -> err bogus.name unknown
    capReset();
    char l6[] = "get bogus.name";
    protoLine(l6, capEmit);
    CHECK_STR(g_out[0], "err bogus.name unknown");

    // protoFeed assembles a line across \r\n and dispatches once on terminator
    capReset();
    const char *stream = "ping\r\n";
    for (const char *p = stream; *p; p++) protoFeed(*p, capEmit);
    CHECK_EQ(g_outN, 1);
    CHECK(strncmp(g_out[0], "ok pong fw=", 11) == 0);
}
