// Minimal UART0 driver for RS485 (MAX14783) with manual DE/RE direction.
// TX is blocking (DE high, send, wait idle, DE low); RX is interrupt-driven into
// a ring buffer drained by uart0RxPop().
#pragma once
#include <stdint.h>

void uart0Init(uint32_t baud);
void uart0Write(const char *data, int len);   // drives DE high, sends, waits idle, DE low
void uart0Puts(const char *s);
bool uart0RxPop(uint8_t *out);                 // true if a byte was dequeued
