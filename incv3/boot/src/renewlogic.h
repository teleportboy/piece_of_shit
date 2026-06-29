#ifndef RENEWLOGIC_H
#define RENEWLOGIC_H


class RenewLogic
{
public:
    RenewLogic(volatile unsigned int &tick);
    void doWork();
private:
    volatile unsigned int &m_tick;
    unsigned int m_startTick;
    unsigned int tick()const;


    bool isFlashWithFirm()const;
    void loadFirm();
    bool loadBinary();
    void clearTick();

    const char *rcvCmd(bool isVopros = false);

    char m_lineBuf[64];
    int m_fullSize = 0;
    void doCmdSize(const char *sizeLine);
    void doCmdGo(const char *sizeLine);
};

#endif // RENEWLOGIC_H
