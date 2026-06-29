// newinc/src/telemetry.h
// Telemetry: reads OUT_TEMP..OUTZ_XL via ism_if and formats one "tel" line per the
// wire contract (decoded by default; raw int16 LSBs with raw=true). Stream timing
// is driven from the main loop via telemetryPoll(now_ms, emit).
#pragma once
#include <stdint.h>
#include "proto.h"   // ProtoEmit

int  telBuildLine(char *out, uint32_t ms, bool raw, bool compact = false);   // returns length
void telemetryStreamSet(int hz, bool raw, bool compact = false);             // hz<=0 disables stream
bool telemetryCompact(void);
void telemetryPoll(uint32_t now_ms, ProtoEmit emit);   // emits a tel line on schedule
bool telemetryStreamOn(void);
int  telemetryHz(void);
bool telemetryRaw(void);
