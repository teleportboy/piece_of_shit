// IncV3 ISM330DLC interactive CLI demo bench.
//
// Boot sequence:
//   SysTick (1 ms) -> gpioInit -> uart0Init -> logInit -> spiInit ->
//   ismSoftReset -> ismConfigure -> storeLoad -> cmdInit -> main loop.
//
// Main loop:
//   drain uart0RxPop() -> protoFeed()     (command dispatch)
//   telemetryPoll(now, emit)              (scheduled tel lines)
//   eventsPoll(now, emit)                 (async evt lines)
//   kick watchdog on PIO0_10 every < 100 ms
//   ledTick(now)                          (non-blocking LED engine)
//
// emit callback sends each line to BOTH RS485 UART and SEGGER RTT (\r\n).
#include "board.h"
#include "uart0.h"
#include "spi.h"
#include "log.h"
#include "ism330dlc.h"
#include "proto.h"
#include "cmd.h"
#include "telemetry.h"
#include "events.h"
#include "store.h"
#include "led.h"
#include "chip.h"   // Chip_GPIO_*, LPC_GPIO_PORT, SysTick_Config
#include "SEGGER_RTT.h"

static volatile uint32_t g_ms = 0;

extern "C" void SysTick_Handler(void) { g_ms++; }

static uint32_t millis(void) { return g_ms; }
static void delayMs(uint32_t d) { uint32_t t = millis(); while (millis() - t < d) {} }

// ---------------------------------------------------------------------------
// Dual-output emit: each protocol response line goes to RS485 UART AND RTT,
// terminated with \r\n per the wire contract.
// A LED blip is requested for each telemetry line (caller decides; see loop).
// ---------------------------------------------------------------------------
static void emitLine(const char *s) {
    // One RS485 transmission, bracketed by leading + trailing CRLF. On the unbiased
    // half-duplex bus, idle-line garbage appears between the device's bursts; the
    // leading CRLF pushes that noise onto its own (discarded) line so each real
    // response line still begins with its protocol tag and parses cleanly.
    char buf[260];
    int n = 0;
    buf[n++] = '\r';
    buf[n++] = '\n';
    for (int i = 0; s[i] != '\0' && n < 256; i++) { buf[n++] = s[i]; }
    buf[n++] = '\r';
    buf[n++] = '\n';
    uart0Write(buf, n);
    SEGGER_RTT_WriteString(0, s);
    SEGGER_RTT_WriteString(0, "\r\n");
}

// ---------------------------------------------------------------------------
// Wrap emitLine so that we can count telemetry emissions inside the loop
// without coupling emit to global LED state.
// ---------------------------------------------------------------------------
static uint32_t g_telBlipNow = 0;

static void emitTelLine(const char *s) {
    emitLine(s);
    ledBlip(g_telBlipNow);   // blip LED whenever a telemetry line is sent
}

// ---------------------------------------------------------------------------
// GPIO init: watchdog kick pin + sensor power enable
// ---------------------------------------------------------------------------
static void gpioInit(void) {
    Chip_GPIO_Init(LPC_GPIO_PORT);
    Chip_GPIO_SetPinDIROutput(LPC_GPIO_PORT, 0, PIN_WD_KICK);
    Chip_GPIO_SetPinState(LPC_GPIO_PORT, 0, PIN_WD_KICK, false);
    Chip_GPIO_SetPinDIROutput(LPC_GPIO_PORT, 0, PIN_INC_PWR);
    Chip_GPIO_SetPinState(LPC_GPIO_PORT, 0, PIN_INC_PWR, true);   // sensor power ON
}

// ---------------------------------------------------------------------------
// RX pump: assembles characters into lines; calls ledBlip once per complete
// command line (detected by seeing the \n that terminates a non-empty line).
// ---------------------------------------------------------------------------
static void rxPump(uint32_t now) {
    uint8_t c;
    static bool g_lineHasData = false;
    while (uart0RxPop(&c)) {
        if (c == '\n') {
            if (g_lineHasData) {
                ledBlip(now);           // complete command line received
                g_lineHasData = false;
            }
        } else if (c != '\r') {
            g_lineHasData = true;
        }
        protoFeed((char)c, emitLine);
    }
}

// ---------------------------------------------------------------------------
// Main
// ---------------------------------------------------------------------------
int main(void) {
    SysTick_Config(F_CPU / 1000u);   // 1 ms tick @ 12 MHz IRC

    gpioInit();
    uart0Init(UART_BAUD);
    logInit();
    ledInit();

    logPrintf("\r\n\r\n=== IncV3 CLI bench (fw=" FW_VERSION ") ===\r\n");

    logStr("Power sensor (INC_PWR=1), waiting turn-on...\r\n");
    delayMs(SENSOR_TURNON_MS);

    spiInit();

    // Check WHO_AM_I and configure sensor
    uint8_t who = ismWhoAmI();
    logPrintf("WHO_AM_I = 0x%02x (expect 0x6A) -> %s\r\n", who, (who == 0x6Au) ? "OK" : "FAIL");

    if (who != 0x6Au) {
        ledError(true);                // fast-blink if sensor not found
    }

    ismSoftReset();
    delayMs(50u);
    ismConfigure();

    if (who == 0x6Au) {
        ledError(false);               // clear error once sensor answers 0x6A
    }

    storeLoad();                       // re-apply saved config if present

    cmdInit(millis);                   // register all protocol verbs

    // Startup flash — 3-flash greeting at boot
    ledStartupFlash(millis());

    logStr("Ready. Send commands via RS485 / RTT.\r\n");

    uint32_t tWd = millis();

    while (1) {
        uint32_t now = millis();

        // --- Watchdog kick (PIO0_10 toggled every WD_KICK_MS) ---
        if (now - tWd >= WD_KICK_MS) {
            tWd = now;
            LPC_GPIO_PORT->NOT[0] = (1u << PIN_WD_KICK);
        }

        // --- Drain UART RX -> protocol feed; LED blip on complete command ---
        rxPump(now);

        // --- Scheduled telemetry (LED blip per tel line) ---
        g_telBlipNow = now;
        telemetryPoll(now, emitTelLine);

        // --- Event polling (async evt lines, no LED blip required) ---
        eventsPoll(now, emitLine);

        // --- LED tick (non-blocking blink engine) ---
        ledTick(now);
    }
}
