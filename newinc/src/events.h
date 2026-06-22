// newinc/src/events.h
// Event detectors: poll the ISM330DLC source registers (WAKE_UP_SRC, TAP_SRC,
// D6D_SRC, FUNC_SRC1) and emit "evt ..." lines per the wire contract. Only event
// classes set via eventsEnable() are reported. ism_if-based -> host-testable.
#pragma once
#include <stdint.h>
#include "proto.h"   // ProtoEmit

enum { EVT_WAKE = 0, EVT_TAP = 1, EVT_6D = 2, EVT_FF = 3, EVT_TILT = 4 };

void eventsEnable(uint32_t mask);                 // bit (1<<EVT_*) per class
void eventsPoll(uint32_t now_ms, ProtoEmit emit);
