#include "led.h"
#include "chip.h"   // LPCOpen Chip_GPIO_* + LPC_GPIO_PORT

static bool     g_error = false;       // fast-blink mode
static uint32_t g_blipUntil = 0;       // activity flash deadline (ms)
static uint32_t g_startupUntil = 0;    // power-on greeting deadline (ms)

static inline void ledRaw(bool on) {
    Chip_GPIO_SetPinState(LPC_GPIO_PORT, 0, PIN_LED, on);   // active HIGH
}

void ledInit(void) {
    Chip_GPIO_SetPinDIROutput(LPC_GPIO_PORT, 0, PIN_LED);
    ledRaw(false);
}

void ledBlip(uint32_t now_ms) {
    g_blipUntil = now_ms + 30u;        // 30 ms flash on activity
}

void ledError(bool on) {
    g_error = on;
}

void ledStartupFlash(uint32_t now_ms) {
    g_startupUntil = now_ms + 1200u;   // ~quick flashes for the first 1.2 s
}

// Priority: power-on greeting > error > activity blip > heartbeat.
void ledTick(uint32_t now_ms) {
    if (now_ms < g_startupUntil) {
        ledRaw(((now_ms / 150u) & 1u) != 0u);   // ~3 Hz flashes at boot
        return;
    }
    if (g_error) {
        ledRaw(((now_ms / 100u) & 1u) != 0u);    // ~5 Hz fast blink = problem
        return;
    }
    if (now_ms < g_blipUntil) {
        ledRaw(true);                            // activity flash
        return;
    }
    ledRaw((now_ms % 1000u) < 50u);              // heartbeat: 50 ms once per second
}
