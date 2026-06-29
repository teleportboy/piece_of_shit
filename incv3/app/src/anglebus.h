#ifndef ANGLEBUS_H
#define ANGLEBUS_H

#include "angleai.h"
#include "uart/modbussimple.h"

class AngleBus
{
public:
    AngleBus(ModBusSimple *bus);
    void doWork();
    static int setZerro(int avgMs);
private:
    ModBusSimple *m_bus;
    AngleAi m_ai;
    unsigned int m_startTick;
    void clearTick();
    unsigned int tick()const;
    void reduceSilient();
    void processCmds();

    void readReg(int func, int address, int count);
    int writeReg(int addr, int value);

    unsigned int m_tickEnd=0;

    int m_magic1 = 0;
    int m_magic2 = 0;
    int m_weakMagic = 0;

    //int m_sleepTicks = 0;
    int m_silientTicks = 0;
    unsigned int m_prevTickForSilient = 0;
    bool m_isSilientUniqEqual = false;
    int m_setNewAddressAfterAnswer = 0;


    bool m_isRsChanged = false;
    bool m_isRefresh = false;
    bool m_isNeedBoot = false;
    bool m_isNewRs = false;
    bool m_isNeedFastReboot = false;

    bool m_is68;

    void startCountdown();

    int setGLevel(int value);
    int setFreq(int value);

    void startNewRs();


    void startBootloader();

};

#endif // ANGLEBUS_H
