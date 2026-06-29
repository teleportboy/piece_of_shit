#ifndef SPILPC_H
#define SPILPC_H


#include <stdint.h>
class SpiLpc
{
public:
    SpiLpc();


    bool isInOperation()const;
    void waitForOperation()const;
    static void disableSpi();
    void enableSpi();


    void send3wait(uint8_t b0,uint8_t b1, uint8_t b2);
    void send2wait(uint8_t b0,uint8_t b1);
    void send(const uint8_t *data, int len);
    void sndRead(const uint8_t *send, int lenSend, uint8_t *read, int lenRead);

    void spiHandler();

    uint32_t m_spiCount = 0;
    uint32_t m_cmdCount = 0;
    uint32_t m_spiReadCount = 0;
private:
    volatile bool m_inOperation = false;
    const uint8_t *m_sendData = nullptr;
    uint8_t *m_readData = nullptr;
    // volatile: иначе под -O2 busy-wait кэшируется в регистре и виснет
    volatile int m_sendLen = 0;
    volatile int m_readLen = 0;

};

extern SpiLpc *spiLpc;

#endif // SPILPC_H
