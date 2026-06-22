// newinc/test/test_params_full.cpp
// Coverage test: every firmware param namespace name must be findable and the
// spot-checks below must hit the exact register bits from the wire-protocol
// contract and ISM330DLC datasheet.
#include "test_main.h"
#include "params.h"
#include "ism330dlc_regs.h"
#include "fake_ism.h"

static const char *NAMES[] = {
    "xl.odr","xl.fs","xl.mode","xl.lpf2","xl.hpcf",
    "g.odr","g.fs","g.mode","g.lpf","g.hpf","g.hpcut",
    "bdu","ifinc",
    "fifo.mode","fifo.odr","fifo.watermark","fifo.dec_xl","fifo.dec_g","fifo.temp",
    "tap.en","tap.ths","tap.axes","tap.double",
    "wake.ths","wake.dur","inact.en","ff.ths","ff.dur",
    "tilt.en","orient.ths","orient.4d",
    "offset.x","offset.y","offset.z","offset.weight",
    "int1.drdy_xl","int1.drdy_g","int1.fth","int1.wake","int1.tap","int1.ff","int1.6d","int1.tilt",
};

void testParamsFull(void) {
    fakeIsmReset();
    for (unsigned i = 0; i < sizeof(NAMES)/sizeof(NAMES[0]); i++)
        CHECK(paramFind(NAMES[i]) != 0);

    // spot-check representative new entries map to the right bits
    CHECK_EQ(paramSet("g.fs", 2000), PARAM_OK);
    CHECK_EQ(fakeIsmPeek(ISM_CTRL2_G) & 0x0C, 0x0C);            // FS_G=11

    CHECK_EQ(paramSet("ff.ths", 312), PARAM_OK);
    CHECK_EQ(fakeIsmPeek(ISM_FREE_FALL) & 0x07, 0x03);           // FF_THS=011

    CHECK_EQ(paramSet("int1.drdy_xl", 1), PARAM_OK);
    CHECK_EQ(fakeIsmPeek(ISM_INT1_CTRL) & 0x01, 0x01);

    CHECK_EQ(paramSet("offset.x", -5), PARAM_OK);
    CHECK_EQ((int8_t)fakeIsmPeek(ISM_X_OFS_USR), -5);

    CHECK_EQ(paramSet("orient.ths", 70), PARAM_OK);
    CHECK_EQ((fakeIsmPeek(ISM_TAP_THS_6D) >> 5) & 0x03, 0x01);  // SIXD_THS=01 (70 deg)
}
