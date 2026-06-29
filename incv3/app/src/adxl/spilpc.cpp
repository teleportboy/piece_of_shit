#include "spilpc.h"
#include <chip.h>
#include "../include/lpc824.h"
#include "commons.h"
#include "uart/uart.h"

// SPI0 CFG биты
#define SPI_CFG_ENABLE (1u)
#define SPI_CFG_MASTER (1u << 2)
#define SPI_CFG_CPHA   (1u << 4)
#define SPI_CFG_CPOL   (1u << 5)
// SPI0 STAT биты
#define SPI_ST_RXRDY   (1u << 0)
#define SPI_ST_TXRDY   (1u << 1)
#ifndef SPI_STAT_MSTIDLE
#define SPI_STAT_MSTIDLE (1u << 8)
#endif
// SPI0 TXDATCTL поля
#define TXCTL_ASSERT_SSEL0 (0xEu << 16)  // SSEL_N=1110 -> SSEL0 asserted
#define TXCTL_EOT          (1u << 20)    // снять CS после этого байта
#define TXCTL_FLEN8        (7u << 24)    // длина кадра = 8 бит (LEN = биты-1)

#define SPI_XFER_MAX 40                  // 1 cmd + до 39 байт данных

SpiLpc *spiLpc = nullptr;

SpiLpc::SpiLpc()
{
    spiLpc = this;
}

// синхронный polled-обмен
bool SpiLpc::isInOperation() const { return false; }
void SpiLpc::waitForOperation() const { }

void SpiLpc::disableSpi()
{
    SPI0_INTENCLR = 0x3F;               // на всякий случай гасим все прерывания SPI0
    for (volatile int i = 1000; --i;);
    (void)SPI0_RXDAT;
}

void SpiLpc::enableSpi()
{
    disableSpi();

    SYSCON_PRESETCTRL    &= ~(1u << 0); // reset SPI0
    SYSCON_SYSAHBCLKCTRL |=  (1u << 11);// clock SPI0
    SYSCON_PRESETCTRL    |=  (1u << 0); // release reset

    // frame-delay ненулевой — нужно ISM330DLC для burst
    SPI0_DLY = 0x00001111;              // pre/post/frame/transfer = по 1 такту
    SPI0_DIV = F_CPU / (500000 / 8);    // ~0.5MHz/8, медленно и надёжно

    // SPI Mode 3 (CPOL=1, CPHA=1)
    SPI0_CFG = SPI_CFG_ENABLE | SPI_CFG_MASTER | SPI_CFG_CPHA | SPI_CFG_CPOL;
    // Прерывания НЕ включаем — режим polled.
}

// Полнодуплексный обмен n байт, CS удерживается низким весь обмен, EOT на последнем.
static void spiXfer(const uint8_t *tx, uint8_t *rx, int n)
{
    for (int i = 0; i < n; i++) {
        while (!(SPI0_STAT & SPI_ST_TXRDY)) { }
        uint32_t ctl = TXCTL_FLEN8 | TXCTL_ASSERT_SSEL0 | tx[i];
        if (i == n - 1)
            ctl |= TXCTL_EOT;
        SPI0_TXDATCTL = ctl;
        while (!(SPI0_STAT & SPI_ST_RXRDY)) { }
        uint8_t r = static_cast<uint8_t>(SPI0_RXDAT & 0xFF);
        if (rx)
            rx[i] = r;
    }
    while (!(SPI0_STAT & SPI_STAT_MSTIDLE)) { }
}

void SpiLpc::send(const uint8_t *data, int len)
{
    m_cmdCount++;
    spiXfer(data, nullptr, len);
}

void SpiLpc::send2wait(uint8_t b0, uint8_t b1)
{
    const uint8_t t[2] = { b0, b1 };
    send(t, 2);
}

void SpiLpc::send3wait(uint8_t b0, uint8_t b1, uint8_t b2)
{
    const uint8_t t[3] = { b0, b1, b2 };
    send(t, 3);
}

void SpiLpc::sndRead(const uint8_t *send, int lenSend, uint8_t *read, int lenRead)
{
    uint8_t tx[SPI_XFER_MAX];
    uint8_t rx[SPI_XFER_MAX];
    int n = lenSend + lenRead;
    if (n > SPI_XFER_MAX)
        n = SPI_XFER_MAX;
    for (int i = 0; i < lenSend && i < n; i++)
        tx[i] = send[i];
    for (int i = lenSend; i < n; i++)
        tx[i] = 0x00;

    m_cmdCount++;
    spiXfer(tx, rx, n);
    m_spiReadCount += static_cast<uint32_t>(lenRead);

    for (int i = 0; i < lenRead && (lenSend + i) < n; i++)
        read[i] = rx[lenSend + i];
}

void SpiLpc::spiHandler() { }   // в polled-режиме не используется

extern "C" void SPI0_IRQHandler(void)
{
    // polled-режим: прерывание не должно происходить; безопасно гасим.
    SPI0_INTENCLR = 0x3F;
}
