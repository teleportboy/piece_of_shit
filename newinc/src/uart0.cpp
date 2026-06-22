// UART0 driver for RS485 (MAX14783) with manual DE/RE direction.
// TX is blocking: DE high -> send bytes -> wait TX idle -> DE low.
// RX is interrupt-driven: UART0_IRQHandler pushes bytes into a static ring buffer;
// the main loop drains it via uart0RxPop().
// The ring buffer is self-contained here; it does NOT include src/ringbuf.h.

#include "uart0.h"
#include "board.h"
#include "chip.h"   // LPCOpen: Chip_UART_*, Chip_SWM_*, Chip_GPIO_*, Chip_Clock_*, NVIC_*

// ---------------------------------------------------------------------------
// Self-contained byte ring buffer (power-of-two size for cheap masking)
// ---------------------------------------------------------------------------
#define RX_BUF_SIZE  128   // must be a power of two

static volatile uint8_t  g_rxBuf[RX_BUF_SIZE];
static volatile uint32_t g_rxHead;   // written by ISR
static volatile uint32_t g_rxTail;   // read by main loop

static inline bool rxEmpty(void) {
    return g_rxHead == g_rxTail;
}

static inline void rxPush(uint8_t c) {
    uint32_t next = (g_rxHead + 1u) & (RX_BUF_SIZE - 1u);
    if (next != g_rxTail) {           // drop on overflow (ring full)
        g_rxBuf[g_rxHead] = c;
        g_rxHead = next;
    }
}

static inline bool rxPop(uint8_t *out) {
    if (rxEmpty()) {
        return false;
    }
    *out = g_rxBuf[g_rxTail];
    g_rxTail = (g_rxTail + 1u) & (RX_BUF_SIZE - 1u);
    return true;
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static int strLen(const char *s) {
    int n = 0;
    while (s[n]) { n++; }
    return n;
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void uart0Init(uint32_t baud) {
    // Initialise ring buffer
    g_rxHead = 0;
    g_rxTail = 0;

    // DE/RE pin: GPIO output, default LOW = receive
    Chip_GPIO_SetPinDIROutput(LPC_GPIO_PORT, 0, PIN_RS485_DE);
    Chip_GPIO_SetPinState(LPC_GPIO_PORT, 0, PIN_RS485_DE, false);

    // Route UART0 TX/RX through the switch matrix
    Chip_SWM_Init();
    Chip_SWM_MovablePinAssign(SWM_U0_TXD_O, PIN_UART_TXD);
    Chip_SWM_MovablePinAssign(SWM_U0_RXD_I, PIN_UART_RXD);

    Chip_UART_Init(LPC_USART0);
    Chip_UART_ConfigData(LPC_USART0, UART_CFG_DATALEN_8 | UART_CFG_PARITY_NONE | UART_CFG_STOPLEN_1);
    Chip_Clock_SetUSARTNBaseClockRate(baud * 16u, true);   // fractional-rate generator base clock
    Chip_UART_SetBaud(LPC_USART0, baud);
    Chip_UART_Enable(LPC_USART0);
    Chip_UART_TXEnable(LPC_USART0);

    // RX by interrupt: enable RXRDY only (TX stays polled). Direction default = receive.
    Chip_UART_IntEnable(LPC_USART0, UART_INTEN_RXRDY);
    NVIC_SetPriority(UART0_IRQn, 3);
    NVIC_EnableIRQ(UART0_IRQn);
}

// ISR: fires when RXRDY is set (a byte has arrived in RXDATA).
// RS485 is half-duplex with no fail-safe bias: when neither end drives the bus
// it floats and the receiver picks up garbage. Such bytes arrive with a framing /
// parity / noise / overrun error, so we drop them; we also keep only printable
// ASCII + CR/LF so residual noise can't corrupt a command line.
extern "C" void UART0_IRQHandler(void) {
    // Read every byte (reading RXDATA clears RXRDY -> no interrupt storm) and keep
    // only ASCII command characters so binary idle-line noise is dropped.
    // We deliberately do NOT gate on framing/overrun error flags: under an idle-noise
    // flood a valid command byte can coincide with a stale error flag, and dropping
    // it would lose real commands (observed: 'info' worked until the error gate was added).
    if (Chip_UART_GetStatus(LPC_USART0) & UART_STAT_RXRDY) {
        uint8_t c = static_cast<uint8_t>(LPC_USART0->RXDATA & 0xFFu);
        if (c == '\n' || c == '\r' || (c >= 0x20u && c < 0x7Fu)) {
            rxPush(c);
        }
    }
}

// Dequeue one byte from the RX ring buffer.
// Returns true and writes *out if a byte is available; false if the buffer is empty.
bool uart0RxPop(uint8_t *out) {
    return rxPop(out);
}

void uart0Write(const char *data, int len) {
    Chip_GPIO_SetPinState(LPC_GPIO_PORT, 0, PIN_RS485_DE, true);   // enable RS485 driver (TX)
    for (int i = 0; i < len; i++) {
        while ((Chip_UART_GetStatus(LPC_USART0) & UART_STAT_TXRDY) == 0) {}
        Chip_UART_SendByte(LPC_USART0, static_cast<uint8_t>(data[i]));
    }
    while ((Chip_UART_GetStatus(LPC_USART0) & UART_STAT_TXIDLE) == 0) {}  // wait shift register empty
    Chip_GPIO_SetPinState(LPC_GPIO_PORT, 0, PIN_RS485_DE, false);  // back to receive
}

void uart0Puts(const char *s) {
    uart0Write(s, strLen(s));
}
