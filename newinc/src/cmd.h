// newinc/src/cmd.h
// Registers all non-parameter protocol verbs (ping/info/caps/dump/reg/stream/
// read/reset/selftest/fifo/save) into proto's command table. caps/get/set are
// handled inside proto.cpp; this module owns everything else and the millis hook
// used by ping/telemetry timestamps.
#pragma once
#include <stdint.h>

void cmdInit(uint32_t (*nowMs)(void));
