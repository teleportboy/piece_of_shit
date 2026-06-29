#include "measholder.h"
#include "fastmath.h"
#include "anglecalculator.h"

MeasHolder::MeasHolder(const MemConfig *cfg):
    m_cfg(cfg)
{

}

const XYZ *MeasHolder::rawG()
{
    if(!m_isRawg){
        m_isRawg = true;
        adxlGetXYZcount(&m_rawg);
        correctRawG(m_rawg);
    }
    return &m_rawg;
}

constexpr static inline int doAnisotropy(int value, uint32_t positive, uint32_t negative)
{
    return value < 0 ? -((((-value) * negative)) >> 14) : ((value * positive) >> 14);
}

void MeasHolder::correctRawG(XYZ &g)
{
    g.x -= m_cfg->rawZerroX;
    g.y -= m_cfg->rawZerroY;
    g.z -= m_cfg->rawZerroZ;

    g.x = doAnisotropy(g.x, m_cfg->rawAnisotropyXPositive, m_cfg->rawAnisotropyXNegative);
    g.y = doAnisotropy(g.y, m_cfg->rawAnisotropyYPositive, m_cfg->rawAnisotropyYNegative);
    g.z = doAnisotropy(g.z, m_cfg->rawAnisotropyZPositive, m_cfg->rawAnisotropyZNegative);

}

//static inline int abs(int i){return i>=0?i:-i;}


/*Если угол больше нуля - записываем значение угла.
Если значение угла меньше нуля - записываем 360 + значение угла (то есть например у нас угол - 60, пишем: 360 + (-60) -> 360 - 60 = 300).
Высчитываем относительный сдвиг - новый угол минус записанное значение. Получаем относительный угол от плюс 180 до минус 180.
Если приходит угол ноль - это угол 360

Угол, который мне нужен - обсчитанный x. В зените показывает 90.
Координаты:
x = radius*cos(ANGLE) + плюс координата по иксу, если не от нуля координат;
y = radius*sin(ANGLE) + плюс координата по игреку, если не от нуля координат;
*/

const Anglies *MeasHolder::direct()
{
    if(!m_isDirect){
        m_isDirect = true;
        const XYZ *v = rawG();

        m_direct = AngleCalculator::calculate(*v, m_cfg->axeAffect);
        m_direct.normirate();

//        if((abs(v->z)+abs(v->y)) > (abs(v->y)+abs(v->x)) )
//            m_direct.ay = -FastMath::atan2000(v->y,v->z);
//        else
//            m_direct.ay = FastMath::atan2000(-v->y,abs(v->x));

//        if((abs(v->z)+abs(v->x)) > (abs(v->y)+abs(v->x)) )
//            m_direct.ax = -FastMath::atan2000(v->x,v->z);
//        else
//            m_direct.ax = -FastMath::atan2000(v->x,abs(v->y));

//        m_direct.az = -FastMath::atan2000(v->x,v->z);
    }
    return &m_direct;
}

const Anglies *MeasHolder::swaped()
{
    if(!m_isSwaped){
        m_isSwaped= true;
        const Anglies *v = direct();
        int swap = m_cfg->axeSwap;
        if(!swap)
            swap = (AxeX << RollX) | (AxeY << RollY) | (AxeZ << RollZ);
        m_swaped.ax = AngleCalculator::chooseAxe(swap >> RollX, v);
        m_swaped.ay = AngleCalculator::chooseAxe(swap >> RollY, v);
        m_swaped.az = AngleCalculator::chooseAxe(swap >> RollZ, v);
    }
    return &m_swaped;
}

const Anglies *MeasHolder::corrected()
{

    if(!m_isCorrected){
        m_isCorrected= true;
//        const XYZ *v = rawG();
//        m_corrected.ay = -FastMath::atan2000(v->y,v->z);
//        m_corrected.ax = -FastMath::atan2000(v->x,v->z);
//        m_corrected.az = -FastMath::atan2000(v->y,v->x);


        m_corrected = *swaped();

        if(m_cfg->isInvertX) m_corrected.ax = -m_corrected.ax;
        if(m_cfg->isInvertY) m_corrected.ay = -m_corrected.ay;
        if(m_cfg->isInvertZ) m_corrected.az = -m_corrected.az;

        if(m_cfg->mulAngleX) m_corrected.ax *= m_cfg->mulAngleX;
        if(m_cfg->mulAngleY) m_corrected.ay *= m_cfg->mulAngleY;
        if(m_cfg->divAngleX) m_corrected.ax /= m_cfg->divAngleX;
        if(m_cfg->divAngleY) m_corrected.ay /= m_cfg->divAngleY;
    }
    return &m_corrected;
}

const Anglies *MeasHolder::relative()
{
    if(!m_isRelative){
        m_isRelative = true;
        const Anglies *v = corrected();
        m_relative.ax = m_cfg->offsetAngleX + v->ax;
        m_relative.ay = m_cfg->offsetAngleY + v->ay;
        m_relative.az = m_cfg->offsetAngleZ + v->az;
        m_relative.normirate();
    }
    return &m_relative;
}

const XYZ *MeasHolder::statMin()
{
    checkLoadStat();
    return &m_statMin;
}

const XYZ *MeasHolder::statMax()
{
    checkLoadStat();
    return &m_statMax;
}

const XYZ *MeasHolder::statJit()
{
    checkLoadStat();
    return &m_statJit;
}

int MeasHolder::statCount()
{
    checkLoadStat();
    return m_statCount;
}

int MeasHolder::temperatureCorrected()
{
    if(!m_isTemper){
        m_isTemper = true;
        const XYZ *v = rawG();
        m_temper = v->t;
        if(m_cfg->mulT) m_temper *= m_cfg->mulT;
        if(m_cfg->divT) m_temper /= m_cfg->divT;
        m_temper += m_cfg->offsetT;
    }
    return m_temper;
}

void MeasHolder::checkLoadStat()
{
    if(!m_isStat){
        m_isStat = true;
        m_statCount = adxlGetStatistic(&m_statMin,&m_statMax,&m_statJit);

        if(m_statCount > 8){
            int cnt = m_statCount / 8;

            m_statJit.x /= cnt;
            m_statJit.y /= cnt;
            m_statJit.z /= cnt;
            m_statJit.t /= cnt;
        }

    }
}

