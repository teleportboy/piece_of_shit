// newinc/test/test_params.cpp
#include "test_main.h"
#include "params.h"
#include "ism330dlc_regs.h"
#include "fake_ism.h"

void testParams(void) {
    fakeIsmReset();

    // set xl.odr 104 -> ODR_XL=0100 in CTRL1_XL bits[7:4] => 0x40
    CHECK_EQ(paramSet("xl.odr", 104), PARAM_OK);
    CHECK_EQ(fakeIsmPeek(ISM_CTRL1_XL) & 0xF0, 0x40);

    // round-trip get
    int32_t v = -1;
    CHECK(paramGet("xl.odr", &v));
    CHECK_EQ(v, 104);

    // set xl.fs 4 -> FS_XL=10 in bits[3:2] => 0x08, must not clobber ODR nibble
    CHECK_EQ(paramSet("xl.fs", 4), PARAM_OK);
    CHECK_EQ(fakeIsmPeek(ISM_CTRL1_XL), 0x48);

    // bdu is a bool in CTRL3_C bit6
    CHECK_EQ(paramSet("bdu", 1), PARAM_OK);
    CHECK_EQ(fakeIsmPeek(ISM_CTRL3_C) & 0x40, 0x40);

    // range rejection: 999 Hz is not a valid xl.odr enum value
    CHECK_EQ(paramSet("xl.odr", 999), PARAM_RANGE);
    // unknown name
    CHECK_EQ(paramSet("nope.nope", 1), PARAM_UNKNOWN);

    // caps line for an enum param
    char buf[160];
    paramCapsLine(paramFind("xl.fs"), buf, sizeof(buf));
    CHECK_STR(buf,
        "cap name=xl.fs kind=param group=accel use=core access=rw type=enum unit=g vals=2,4,8,16");
}
