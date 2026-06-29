#ifndef ANGLECONFIG_H
#define ANGLECONFIG_H

#include <stdint.h>
//#include "modbusangleconsts.h"

//typedef unsigned int uint32_t;
//typedef int int32_t;

struct MemConfig{
    uint32_t id;
    uint32_t version;
    uint32_t protocol;  //485, 'T', 'A'
    uint32_t RsBaudrate;
    uint32_t RsParity;
    uint32_t RsStopBits;
    uint32_t RsCalculatedFrac;
    uint32_t RSCalculatedDop;
    uint32_t saveSequence;

     int32_t offsetT;
     int32_t mulT;
     int32_t divT;
     int32_t offsetAngleX;
     int32_t offsetAngleY;
     int32_t offsetAngleZ;
     int32_t mulAngleX;
     int32_t mulAngleY;
     int32_t axeAffect;
     int32_t divAngleX;
     int32_t divAngleY;
     int32_t axeSwap;
    uint32_t isSwapXY;
    uint32_t isInvertX;
    uint32_t isInvertY;
    uint32_t isInvertZ;
    uint32_t autoSendMs;

    uint32_t scaleForG;
    uint32_t sensorFrequency;
    uint32_t isSensorHalfFilter;
    uint32_t filterExp;

     int32_t rawZerroX:10;//+-512
     int32_t rawZerroY:10;//+-512
     int32_t rawZerroZ:11;//+-1024
     int32_t :1;

    uint32_t rawAnisotropyXPositive:16;// real value = (X * rawAnisotropyXPositive) >> 14  (/8192)
    uint32_t rawAnisotropyXNegative:16;// coef = 4096*4096 / max  (ideal 2048)

    uint32_t rawAnisotropyYPositive:16;// real value = (Y * rawAnisotropyYPositive) >> 14  (/8192)
    uint32_t rawAnisotropyYNegative:16;// coef = 4096*4096 / max  (ideal 2048)

    uint32_t rawAnisotropyZPositive:16;// real value = (Z * rawAnisotropyZPositive) >> 14  (/8192)
    uint32_t rawAnisotropyZNegative:16;// coef = 4096*4096 / max  (ideal 2048)


    void setDeafult();
    void correct(bool force = false);

    // true, если конфиг во флеше пригоден к работе (правильный magic-признак
    // version, ненулевая/непортовая анизотропия). На стёртом секторе -> false.
    bool isValid() const;

};


class AngleConfig
{
public:
    static AngleConfig *instance();
    MemConfig *currentConfig();
    const MemConfig *flashConfig();
    void saveConfig(int magic1,int magic2);

    bool ensureValid();
private:
    AngleConfig();

    MemConfig m_current;
};

#endif // ANGLECONFIG_H
