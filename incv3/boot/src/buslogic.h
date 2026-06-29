#ifndef BUSLOGIC_H
#define BUSLOGIC_H

#include "uart/modbussimple.h"

class BusLogic
{
public:
    BusLogic(ModBusSimple *bus);
    void doWork();
private:
    ModBusSimple *m_bus;
    unsigned int m_startTick;
    void clearTick();
    unsigned int tick()const;
    void processCmds();
    unsigned int m_currentWaitMs;

    void readReg(int func, int address, int count);
    void writeReg(int addr, int value);
    void writeData(int addr, const char *data, int len);

    unsigned int m_fullSize = 0;
    unsigned int m_currentPos = 0;
    bool m_isMagicOk1 = false;
    bool m_isMagicOk2 = false;

    int m_status = 0;
    int m_posInSecor = 0;
    int m_writeAddress = 0;

    int m_prgStatus = 0;

    bool isMagicOk()const;


    void loadOneSymvol(char c);
    void prepareProgramm();


    bool setSize(unsigned int size);

    bool checkFirmware(const char *sector);
};

#endif // BUSLOGIC_H
