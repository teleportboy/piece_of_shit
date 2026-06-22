#include "spi.h"
#include "board.h"
#include "ism330dlc_regs.h"   // ISM_SPI_READ / ISM_SPI_WRITE
#include "lpc824.h"           // bare SPI0_* / SYSCON_* register macros
#include "chip.h"             // Chip_SWM_* for pin routing

// SPI0 CFG bits
#define SPICFG_ENABLE   (1u << 0)
#define SPICFG_MASTER   (1u << 2)
#define SPICFG_CPHA     (1u << 4)
#define SPICFG_CPOL     (1u << 5)
// SPI0 STAT bits
#define SPISTAT_RXRDY   (1u << 0)
#define SPISTAT_TXRDY   (1u << 1)
#define SPISTAT_MSTIDLE (1u << 8)
// SPI0 TXDATCTL fields
#define TXCTL_ASSERT_SSEL0 (0xEu << 16)  // SSEL_N = 1110 -> SSEL0 asserted, others off
#define TXCTL_EOT          (1u << 20)    // deassert SSEL after this frame
#define TXCTL_FLEN8        (7u << 24)    // frame length = 8 bits (LEN = bits-1)

#define SPI_XFER_MAX 33                  // 1 command byte + up to 32 data bytes

void spiInit(void) {
    // Route SPI0 pins through the switch matrix
    Chip_SWM_Init();
    Chip_SWM_MovablePinAssign(SWM_SPI0_SCK_IO,   PIN_SPI_SCK);
    Chip_SWM_MovablePinAssign(SWM_SPI0_MOSI_IO,  PIN_SPI_MOSI);
    Chip_SWM_MovablePinAssign(SWM_SPI0_MISO_IO,  PIN_SPI_MISO);
    Chip_SWM_MovablePinAssign(SWM_SPI0_SSEL0_IO, PIN_SPI_SSEL);

    SYSCON_SYSAHBCLKCTRL |= (1u << 11);   // enable SPI0 clock
    SYSCON_PRESETCTRL    &= ~(1u << 0);   // assert SPI0 reset
    SYSCON_PRESETCTRL    |=  (1u << 0);   // release SPI0 reset

    SPI0_DIV = (F_CPU / SPI_HZ) - 1;      // SCK = main_clk / (DIV + 1)
    SPI0_DLY = 0x00001111;                // 1-tick pre/post/frame/transfer delays
    SPI0_CFG = SPICFG_ENABLE | SPICFG_MASTER
             | (ISM_SPI_CPHA ? SPICFG_CPHA : 0u)
             | (ISM_SPI_CPOL ? SPICFG_CPOL : 0u);
}

// Full-duplex transfer of n bytes holding CS low; rx may be nullptr.
static void spiXfer(const uint8_t *tx, uint8_t *rx, int n) {
    for (int i = 0; i < n; i++) {
        while (!(SPI0_STAT & SPISTAT_TXRDY)) {}
        uint32_t ctl = TXCTL_FLEN8 | TXCTL_ASSERT_SSEL0 | tx[i];
        if (i == n - 1) ctl |= TXCTL_EOT;     // release CS after the last byte
        SPI0_TXDATCTL = ctl;
        while (!(SPI0_STAT & SPISTAT_RXRDY)) {}
        uint8_t r = static_cast<uint8_t>(SPI0_RXDAT & 0xFF);
        if (rx) rx[i] = r;
    }
    while (!(SPI0_STAT & SPISTAT_MSTIDLE)) {}
}

void spiReadRegs(uint8_t reg, uint8_t *buf, int n) {
    if (n > SPI_XFER_MAX - 1) n = SPI_XFER_MAX - 1;
    uint8_t tx[SPI_XFER_MAX];
    uint8_t rx[SPI_XFER_MAX];
    tx[0] = static_cast<uint8_t>(ISM_SPI_READ | reg);
    for (int i = 0; i < n; i++) tx[1 + i] = 0x00;
    spiXfer(tx, rx, n + 1);
    for (int i = 0; i < n; i++) buf[i] = rx[1 + i];
}

uint8_t spiReadReg(uint8_t reg) {
    uint8_t v = 0;
    spiReadRegs(reg, &v, 1);
    return v;
}

void spiWriteReg(uint8_t reg, uint8_t val) {
    uint8_t tx[2] = { static_cast<uint8_t>(ISM_SPI_WRITE | reg), val };
    spiXfer(tx, nullptr, 2);
}
