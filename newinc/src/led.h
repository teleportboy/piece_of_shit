// Liveness indicator — IR204A LED on PIO0_0 (active HIGH, 510R to GND).
// NOTE: IR204A is a 940 nm INFRARED LED — invisible to the eye, visible via a phone camera.
//
// Non-blocking blink engine: call ledTick(now_ms) every main-loop iteration.
//   - background "heartbeat": a short flash once per second  => "firmware alive"
//   - ledBlip(now): a brief activity flash (command received / telemetry sent)
//   - ledError(true): continuous fast blink (e.g. sensor not found / bad command)
#pragma once
#include <stdint.h>

#define PIN_LED 0   // PIO0_0 -> 510R -> IR204A -> GND (active HIGH)

void ledInit(void);
void ledTick(uint32_t now_ms);     // drive the LED; call every loop
void ledBlip(uint32_t now_ms);     // request a brief activity flash
void ledError(bool on);            // enable/disable fast error-blink mode
void ledStartupFlash(uint32_t now_ms); // request the 3-flash power-on greeting
