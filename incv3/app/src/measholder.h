#ifndef MEASHOLDER_H
#define MEASHOLDER_H

#include "adxl/adxl363.h"
#include "angleconfig.h"
// swap, invert, mul, div, offset

#include "anglecalculator.h"

class MeasHolder
{
public:
    MeasHolder(const MemConfig *cfg);

    const XYZ *rawG();



    const Anglies *direct();
    const Anglies *swaped();
    const Anglies *corrected();
    const Anglies *relative();

    const XYZ *statMin();
    const XYZ *statMax();
    const XYZ *statJit();
    int statCount();

    int temperatureCorrected();

private:
    const MemConfig *m_cfg;


    XYZ     m_rawg;
    Anglies m_direct;
    Anglies m_swaped;
    Anglies m_corrected;
    Anglies m_relative;
    int     m_temper;

    bool m_isRawg = false;
    bool m_isDirect = false;
    bool m_isSwaped = false;
    bool m_isCorrected = false;
    bool m_isRelative = false;
    bool m_isTemper = false;
    bool m_isStat = false;


    XYZ m_statMin;
    XYZ m_statMax;
    XYZ m_statJit;
    int m_statCount;

    void checkLoadStat();
    void correctRawG(XYZ &g);
};

#endif // MEASHOLDER_H
