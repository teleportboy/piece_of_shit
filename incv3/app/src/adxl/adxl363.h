#ifndef ADXL363_H
#define ADXL363_H

#include <stdint.h>
#include "adxltypes.h"
//#include "adxl363registers.h"

void adxlReset();
//void adxlSetRange(AdxlRange range);
//void adxlSetOdr(AdxlOdr odr);
//void adxlSetBandwidth(AdxlHalfBandwidth bw);

int16_t adxl_X(void);
int16_t adxl_Y(void);
int16_t adxl_Z(void);

//AdxlRange adxlRange(void);
//AdxlOdr adxlOdr(void);
//AdxlHalfBandwidth adxlBW(void);


inline bool constexpr operator!=(const XYZ &a, const XYZ &b)
{
    return a.x != b.x || a.y != b.y || a.z != b.z || a.t != b.t;
}

void adxlDoWork();

uint32_t adxlGetXYZraw(XYZ &xyz);

void adxlGetXYZcount(XYZ *xyz);
int aadxlGetTemperature();

unsigned int adxlGetStatistic(XYZ *min,XYZ *max,XYZ *jitt);

void adxlSetFilterExp(int exp,bool isWait = true);
int adxlGetFilterExp();

int adxlStartsCount();
bool isAdxlBegin();
void restartIfBad();

void setAdxlConfigCtl();
void clearWdtAdxl();


void needAdxlRefresh();

#endif  // ADXL363_H
