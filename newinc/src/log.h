// Dual-channel logger: writes to RS485 UART (CANET200) and SEGGER RTT (J-Link/SWD).
#pragma once

void logInit(void);
void logStr(const char *s);
void logPrintf(const char *fmt, ...);   // %d %u %x %X %c %s %%, with optional zero/space pad width (e.g. %02x)
