#ifndef ANGLEAI_H
#define ANGLEAI_H


#include "adxl/adxltypes.h"
#include <stdint.h>


class AngleAi
{
public:
    AngleAi();

    void checkStart();
    bool isActive()const;

    int m_mode = 0; // 0 nothing, 1 - start, 2 - do, 3 - end
    uint16_t cmd = 0;
    uint16_t index = 0;
    uint16_t resultCode = 0;
    uint16_t resultLen = 0;
    uint16_t sequence = 0;
    uint16_t args[4];
    uint16_t data[1024];



    uint16_t currentStreamPackNumber = 0;
    uint16_t readyStreamPackNumber = 0;

    int  startIndexForCurrentStream()const;

    int getCurrentReadPack(); // если готовится текущий - то отдаем предыдущий.

    void wdtFill();

private:
    void start();
    void done();
    void process();

    void workFillGPrepare();
    void workFillGProcess();
    int m_firstSeq = 0;
    uint32_t m_currSeq = 0;

    int m_filledSilientPacks = 0;

    //int m_prevFull = 0;

    XYZ m_prevG;


    void placeTick();
    void placeDiff(const XYZ &diff);
    void placeFull(const XYZ &full);
};

#endif // ANGLEAI_H
