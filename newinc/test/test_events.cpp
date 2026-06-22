// newinc/test/test_events.cpp
// Unit tests for events.cpp: verify that ISM330DLC source-register bits are
// correctly decoded into "evt ..." lines per the wire-protocol contract.
#include "test_main.h"
#include "events.h"
#include "ism330dlc_regs.h"
#include "fake_ism.h"
#include <string.h>

static char g_ev[8][96]; static int g_evN;
static void evEmit(const char *s) { strncpy(g_ev[g_evN], s, 95); g_ev[g_evN++][95] = 0; }

void testEvents(void) {
    fakeIsmReset();
    eventsEnable((1u<<EVT_WAKE)|(1u<<EVT_TAP)|(1u<<EVT_6D)|(1u<<EVT_FF)|(1u<<EVT_TILT));

    // wake on Y axis: WU_IA(bit3) + Y_WU(bit1)
    g_evN = 0; fakeIsmPreset(ISM_WAKE_UP_SRC, (1<<3)|(1<<1));
    eventsPoll(100, evEmit);
    CHECK_EQ(g_evN, 1);
    CHECK_STR(g_ev[0], "evt wake axis=y ms=100");

    // double tap: TAP_IA(bit6)+DOUBLE_TAP(bit4)
    g_evN = 0; fakeIsmPreset(ISM_WAKE_UP_SRC, 0); fakeIsmPreset(ISM_TAP_SRC, (1<<6)|(1<<4));
    eventsPoll(200, evEmit);
    CHECK_STR(g_ev[0], "evt tap kind=double ms=200");

    // 6D face up: D6D_IA(bit6)+ZH(bit5)
    g_evN = 0; fakeIsmPreset(ISM_TAP_SRC, 0); fakeIsmPreset(ISM_D6D_SRC, (1<<6)|(1<<5));
    eventsPoll(300, evEmit);
    CHECK_STR(g_ev[0], "evt 6d face=up ms=300");

    // free-fall: WAKE_UP_SRC FF_IA(bit5)
    g_evN = 0; fakeIsmPreset(ISM_D6D_SRC, 0); fakeIsmPreset(ISM_WAKE_UP_SRC, (1<<5));
    eventsPoll(400, evEmit);
    CHECK_STR(g_ev[0], "evt freefall ms=400");

    // tilt: FUNC_SRC1 TILT_IA(bit5)
    g_evN = 0; fakeIsmPreset(ISM_WAKE_UP_SRC, 0); fakeIsmPreset(ISM_FUNC_SRC1, (1<<5));
    eventsPoll(500, evEmit);
    CHECK_STR(g_ev[0], "evt tilt ms=500");

    // disabled categories produce nothing
    g_evN = 0; eventsEnable(0); fakeIsmPreset(ISM_TAP_SRC, (1<<6)|(1<<5));
    eventsPoll(600, evEmit);
    CHECK_EQ(g_evN, 0);
}
