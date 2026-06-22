// newinc/test/test_telemetry.cpp
#include "test_main.h"
#include "telemetry.h"
#include "params.h"
#include "ism330dlc_regs.h"
#include "fake_ism.h"
#include <string.h>

void testTelemetry(void) {
    fakeIsmReset();
    // accel on +-2g 104Hz, gyro on +-250dps 104Hz
    paramSet("xl.odr", 104); paramSet("xl.fs", 2);
    paramSet("g.odr", 104);  paramSet("g.fs", 250);

    // OUT_TEMP=0x0100 (256 -> +1.00 C over 25 => 26.00), gyro X=100 (875 mdps),
    // accel Z=16393 (~ +1000 mg at 0.061 mg/LSB *16393/1000)
    fakeIsmPreset(ISM_OUT_TEMP_L, 0x00); fakeIsmPreset(ISM_OUT_TEMP_H, 0x01);
    fakeIsmPreset(ISM_OUTX_L_G, 100); fakeIsmPreset(ISM_OUTX_H_G, 0);
    fakeIsmPreset(ISM_OUTZ_L_XL, 0x09); fakeIsmPreset(ISM_OUTZ_H_XL, 0x40); // 0x4009 = 16393

    fakeIsmPreset(ISM_STATUS_REG, 0x07);

    char out[160];
    telBuildLine(out, 1234, false);
    // decoded: temp 26.00, gyro x=875, accel z=999 (16393*61/1000)
    CHECK(strncmp(out, "tel ms=1234 ", 12) == 0);
    CHECK(strstr(out, "xl_mg=") != 0);
    CHECK(strstr(out, "g_mdps=") != 0);
    CHECK(strstr(out, "temp_c=26.00") != 0);
    CHECK(strstr(out, "st=0x07") != 0);
    CHECK(strstr(out, ",999")   != 0);     // accel z decoded
    CHECK(strstr(out, "875,")   != 0);     // gyro x decoded

    // raw mode: keys xl=/g=/temp=, raw int16
    telBuildLine(out, 5, true);
    CHECK(strstr(out, "xl=")   != 0);
    CHECK(strstr(out, "g=")    != 0);
    CHECK(strstr(out, "temp=256") != 0);
    CHECK(strstr(out, "16393") != 0);

    // gyro off -> no g_mdps field
    fakeIsmReset(); paramSet("xl.odr", 104); paramSet("xl.fs", 2);  // g.odr stays 0 = off
    telBuildLine(out, 1, false);
    CHECK(strstr(out, "g_mdps=") == 0);
    CHECK(strstr(out, "xl_mg=")  != 0);
}
