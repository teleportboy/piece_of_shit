#include "adxl363.h"
#include "../include/lpc824.h"
#include "adxl/spilpc.h"
#include "commons.h"
#include <string.h>
#include "angleconfig.h"
#include "uart/uart.h"
#include <chip.h>
#include "adxl363registers.h"
#include "ism330dlc_regs.h"


//first 3 registers
#define ADXL363_SIGNATURE 0x00ad1df3

#define PinAdxlPowerSwitch 1

static int m_adxlStartsCount = 0;
extern void sleep(int ms);
static void adxlPowerSet(int isOn)
{
    GPIO_DIR0 |= (1<<PinAdxlPowerSwitch);
    LPC_GPIO_PORT->CLR[0] = (1 << PinAdxlPowerSwitch);
    if(!isOn)
        return;
    sleep(100);
    LPC_GPIO_PORT->SET[0] = (1 << PinAdxlPowerSwitch);
    sleep(30);
    m_adxlStartsCount++;
}

extern "C" void SPI0_IRQHandler(void);
void resetMe();
void resetMeFast();
void prepareFastReset();

union RawXyzValues{
    struct {
        int16_t xk;
        int16_t yk;
        int16_t zk;
        int16_t tk;
    }value;
    uint8_t raw[sizeof(value)];
//    constexpr inline int xh()const{return static_cast<int16_t>(raw[0] | (raw[1]<<8));}
//    constexpr inline int yh()const{return static_cast<int16_t>(raw[2] | (raw[3]<<8));}
//    constexpr inline int zh()const{return static_cast<int16_t>(raw[4] | (raw[5]<<8));}
//    constexpr inline int xk()const{return static_cast<int16_t>(raw[7] | (raw[6]<<8));}
//    constexpr inline int yk()const{return static_cast<int16_t>(raw[3] | (raw[2]<<8));}
//    constexpr inline int zk()const{return static_cast<int16_t>(raw[5] | (raw[4]<<8));}

    constexpr inline int x()const{return value.xk;}
    constexpr inline int y()const{return value.yk;}
    constexpr inline int z()const{return value.zk;}
    constexpr inline int t()const{return value.tk;}
};


union AnyData{
    char raw[32];
    uint8_t uraw[32];
    int16_t  i16[16];
    uint16_t u16[16];
    uint32_t u32[8];
};


//////////////////////////////////////////////////////////////////////////


//static AdxlRange m_currentRange = adxlr_2g;
//static AdxlOdr m_currentOdr = adxl_odr_100;
//static AdxlHalfBandwidth m_currentBW = adxl_bw_1;
//static unsigned int m_xyzCmdIx = 0;
//static int m_changeFilterCtl = 0;

//static unsigned int m_xyzRxCurIx = 0;


static XYZ sumXYZ = {0,0,0,0};          //суммарка для фильтра
static XYZ minXYZ = {0,0,0,0};
static XYZ maxXYZ = {0,0,0,0};
static XYZ jittXYZ = {0,0,0,0};
static XYZ currentXYZ = {0,0,0,0};      //фильтрованные значения
static XYZ m_currValues = {0,0,0,0};    //сырые значения
static XYZ prevChangedXYZ = {0,0,0,0};
static unsigned int statCount = 0;
static int rollFilter = 5-3;
static int rollFilterTemper = 16;


static int noChangesSpiCountX = 0;
static int noChangesSpiCountY = 0;
static int noChangesSpiCountZ = 0;
//static int noChangesSpiCount = 0;
//static int noTotalChangesSpiCount = 0;


static int fullReceiveCount = 0;
static uint32_t measSequence = 0;


static RawXyzValues xyzReceiving;

#define BEGIN_MEAS_PROPUSK 5
static volatile int beginPropusk = BEGIN_MEAS_PROPUSK;



static inline constexpr int abs(int a){return a>=0?a:-a;}

static bool isWasInited = false;
static bool isNeedRefresh = true;
static bool isInRefresh = false;

static void clearStatistic()
{
    memset(&minXYZ,0,sizeof(minXYZ));
    memset(&maxXYZ,0,sizeof(maxXYZ));
    memset(&jittXYZ,0,sizeof(jittXYZ));
    statCount = 0;
}

extern volatile unsigned int tickVar;
static uint32_t m_prevTickOpros = 0;
static bool m_isWaitSpiAnswer = false;

static uint32_t m_prevTickTemper = 0;
static bool m_isTemperRead = false;     // идёт чтение температуры
static int16_t m_lastTemper = 0;        // последнее сырое значение

uint32_t debugZaprosCount = 0;

//static int uartLog = 300;

// CTRL1_XL: ODR[7:4] | FS[3:2]
static uint8_t calcCfgByte()
{
    const MemConfig *cfg = AngleConfig::instance()->currentConfig();
    uint8_t bb = ism330OdrConvert(cfg->sensorFrequency) | ism330RangeConvert(cfg->scaleForG);
    return bb;
}

// счётчик несовпадений WHO_AM_I
static int m_whoAmIErrors = 0;


// статические командные байты (живут дольше обмена)
static const uint8_t ismReadAccelCmd = ISM_RD(ISM_OUTX_L_XL);   // 0x28 burst -> X,Y,Z (6 bytes)
static const uint8_t ismReadTemperCmd = ISM_RD(ISM_OUT_TEMP_L); // 0x20 burst -> T   (2 bytes)
static const uint8_t ismReadWhoAmICmd = ISM_RD(ISM_WHO_AM_I);   // 0x0F -> 0x6A
static uint8_t ismTemperRaw[2] = {0,0};

void adxlDoWork()
{
    if(!isWasInited)
        return;

    if(m_isWaitSpiAnswer){
        if(spiLpc->isInOperation())
            return;
        m_isWaitSpiAnswer = false;
        if(isInRefresh){
            isInRefresh = false;
            return;
        }

        if(m_isTemperRead){
            m_isTemperRead = false;
            m_lastTemper = static_cast<int16_t>(ismTemperRaw[0] | (ismTemperRaw[1] << 8));
            return;
        }

        // 16 бит -> +-2048 (>>4), как у ADXL363
        m_currValues.x = xyzReceiving.value.xk >> 4;
        m_currValues.y = xyzReceiving.value.yk >> 4;
        m_currValues.z = xyzReceiving.value.zk >> 4;
        m_currValues.t = m_lastTemper;

        fullReceiveCount++;  //самосбрасывается в других частях программы для антисброса
        measSequence++; //для измерения и засечки факта измерения

        noChangesSpiCountX = prevChangedXYZ.x == m_currValues.x ? noChangesSpiCountX + 1 : 0;
        noChangesSpiCountY = prevChangedXYZ.y == m_currValues.y ? noChangesSpiCountY + 1 : 0;
        noChangesSpiCountZ = prevChangedXYZ.z == m_currValues.z ? noChangesSpiCountZ + 1 : 0;
        prevChangedXYZ = m_currValues;

        if(beginPropusk){
            beginPropusk--;
            sumXYZ.x = m_currValues.x << rollFilter;
            sumXYZ.y = m_currValues.y << rollFilter;
            sumXYZ.z = m_currValues.z << rollFilter;
            sumXYZ.t = m_currValues.t << rollFilterTemper;
        }else{
            sumXYZ.x = (sumXYZ.x - (sumXYZ.x >> rollFilter      )) + m_currValues.x;
            sumXYZ.y = (sumXYZ.y - (sumXYZ.y >> rollFilter      )) + m_currValues.y;
            sumXYZ.z = (sumXYZ.z - (sumXYZ.z >> rollFilter      )) + m_currValues.z;
            sumXYZ.t = (sumXYZ.t - (sumXYZ.t >> rollFilterTemper)) + m_currValues.t;

            currentXYZ.x = sumXYZ.x >> rollFilter;
            currentXYZ.y = sumXYZ.y >> rollFilter;
            currentXYZ.z = sumXYZ.z >> rollFilter;
            currentXYZ.t = sumXYZ.t >> rollFilterTemper;


            if(!minXYZ.x || minXYZ.x > m_currValues.x) minXYZ.x = m_currValues.x;
            if(!minXYZ.y || minXYZ.y > m_currValues.y) minXYZ.y = m_currValues.y;
            if(!minXYZ.z || minXYZ.z > m_currValues.z) minXYZ.z = m_currValues.z;
            if(!minXYZ.t || minXYZ.t > m_currValues.t) minXYZ.t = m_currValues.t;

            if(!maxXYZ.x || maxXYZ.x < m_currValues.x) maxXYZ.x = m_currValues.x;
            if(!maxXYZ.y || maxXYZ.y < m_currValues.y) maxXYZ.y = m_currValues.y;
            if(!maxXYZ.z || maxXYZ.z < m_currValues.z) maxXYZ.z = m_currValues.z;
            if(!maxXYZ.t || maxXYZ.t < m_currValues.t) maxXYZ.t = m_currValues.t;

            jittXYZ.x += abs(currentXYZ.x - m_currValues.x);
            jittXYZ.y += abs(currentXYZ.y - m_currValues.y);
            jittXYZ.z += abs(currentXYZ.z - m_currValues.z);
            jittXYZ.t += abs(currentXYZ.t - m_currValues.t);
            statCount++; //для статистики, сбарсывается при её чтении
        }
    }



    if(isNeedRefresh){
        tickVar+=20;
        isNeedRefresh = false;
        isInRefresh = true;
        spiLpc->send2wait(ISM_WR(ISM_CTRL1_XL), calcCfgByte());
        m_isWaitSpiAnswer = true;
        statCount += 1000;
    }else{
        uint32_t tt = tickVar - m_prevTickOpros;
        if(tt < 11)
            return;
        m_prevTickOpros = tickVar;

        if((tickVar - m_prevTickTemper) >= 100){
            m_prevTickTemper = tickVar;
            spiLpc->sndRead(&ismReadTemperCmd, 1, ismTemperRaw, 2);
            m_isWaitSpiAnswer = true;
            m_isTemperRead = true;
            return;
        }

        //if(--uartLog > 0) u->puts("#");
        spiLpc->sndRead(&ismReadAccelCmd, 1, xyzReceiving.raw, 6);
        m_isWaitSpiAnswer = true;
        debugZaprosCount++;

    }
}

void setAdxlConfigCtl()
{
    const MemConfig *cfg = AngleConfig::instance()->currentConfig();

    // CTRL1_XL = ODR | FS; гироскоп выкл
    spiLpc->send2wait(ISM_WR(ISM_CTRL1_XL), calcCfgByte());
    adxlSetFilterExp(cfg->filterExp - 4,true);
}

void adxlReset()
{
//    u->puts("{Res-");
    spiLpc->disableSpi();


    for (volatile int i = 1000; --i;); //wait little bit
    adxlPowerSet(1);   //питание датчика вкл (GPIO)


    spiLpc->enableSpi();
//    u->puts("*");

    uint8_t who = 0xFF;
    spiLpc->sndRead(&ismReadWhoAmICmd, 1, &who, 1);
    spiLpc->waitForOperation();
    if(who != ISM330_WHO_AM_I_VALUE)
        m_whoAmIErrors++;

    spiLpc->send2wait(ISM_WR(ISM_CTRL3_C), 0x01);
    sleep(50);

    spiLpc->send2wait(ISM_WR(ISM_CTRL3_C), 0x44);
    spiLpc->send2wait(ISM_WR(ISM_CTRL4_C), 0x04);
    spiLpc->send2wait(ISM_WR(ISM_CTRL1_XL), calcCfgByte());
    spiLpc->send2wait(ISM_WR(ISM_CTRL2_G), 0x00);


    for (volatile int i = 1000; --i;); //wait little bit


    fullReceiveCount = 0;
    noChangesSpiCountX = 0;
    noChangesSpiCountY = 0;
    noChangesSpiCountZ = 0;
    beginPropusk = BEGIN_MEAS_PROPUSK;
    m_lastTemper = 0;
    m_prevTickTemper = 0;
    m_isTemperRead = false;
    clearStatistic();

    isWasInited = true;
//    u->puts("*");
}

static int noSpiByRequests = 0;
static int resetRequestCount = 0;
static uint32_t prevTick = 0;

void restartIfBad()
{
    if(prevTick != tickVar){
        prevTick = tickVar;
        if(fullReceiveCount){
            noSpiByRequests = 0;
            fullReceiveCount = 0;
        }else{
            noSpiByRequests++;
        }

    }

//    if(tickVar > 30*60*1000){
//        adxlPowerSet(0);
//        prepareFastReset();
//        resetMe();
//    }

    if(tickVar < 5000)
        return;

    //100 ~ per second
    bool isSpiFreeze = noChangesSpiCountX > 600 || noChangesSpiCountY > 600 || noChangesSpiCountZ > 600;
    bool isSpiBad    = noChangesSpiCountX > 100 && noChangesSpiCountY > 100 && noChangesSpiCountZ > 100;
    bool isNoSpi     = noSpiByRequests > 10 * 10; // call ~ 1..10 ms -> reset: 100..1000ms

    if(isNoSpi){ //тут точно мы повисли...
        if(++resetRequestCount < 3){
            spiLpc->disableSpi();
            spiLpc->enableSpi();
            noSpiByRequests = 0;
        }else{
            adxlPowerSet(0);
            prepareFastReset();
            resetMe();
        }
        return;
    }

    if(isSpiBad || isSpiFreeze){
        if(++resetRequestCount < 4){
            adxlReset();
            noChangesSpiCountX >>= 1;
            noChangesSpiCountY >>= 1;
            noChangesSpiCountZ >>= 1;
        }else{
            adxlPowerSet(0);
            prepareFastReset();
            resetMe();
        }
        return;
    }
}


void adxlGetXYZcount(XYZ *xyz)
{
    if(xyz)
        *xyz = currentXYZ;
}


int aadxlGetTemperature()
{
//    return
//    spiExchange.doPack(CmdRead, AR_TEMP_L, 2);
//    return spiExchange.resultu16()[0];
    return m_currValues.t;
}



unsigned int adxlGetStatistic(XYZ *min, XYZ *max, XYZ *jitt)
{
    //for(;;){
    //volatile unsigned int lock = lockStatCount;
    volatile unsigned int cnt = statCount;
    if(min)
        *min = minXYZ;
    if(max)
        *max = maxXYZ;
    if(jitt)
        *jitt = jittXYZ;

    clearStatistic();

    //if(lock == lockStatCount){
    //isNeedClearStatistic = true;
    return cnt;
    //}
    //}
}

void adxlSetFilterExp(int exp, bool isWait)
{
    ((void)(isWait));
    int roll = exp>3 ? exp-3 : 1;
    if(roll > 20)
        roll = 20;
    if(rollFilter != roll){
        rollFilter = roll;
        beginPropusk = BEGIN_MEAS_PROPUSK;
        //while(isWait && beginPropusk);
    }
}

int adxlStartsCount()
{
    return m_adxlStartsCount;
}

bool isAdxlBegin()
{
    return beginPropusk;
}

int adxlGetFilterExp()
{
    return rollFilter;
}

uint32_t adxlGetXYZraw(XYZ &xyz)
{
    xyz = m_currValues;
    return measSequence;



//    for(;;){
//        volatile int seq = measSequence;
//        if(seq != afterSequence || !afterSequence){
//            xyz = m_currValues;
//            if(seq == measSequence){
//                return seq;
//            }
//        }
//    }


//    xyz = m_currValues;
//    return measSequence;
//    for(;;){
//        volatile int seq = measSequence;
//        if(seq != afterSequence || !afterSequence){
//            xyz = m_currValues;
//            if(seq == measSequence){
//                return seq;
//            }
//        }
//    }
}

void clearWdtAdxl()
{
    noSpiByRequests = 0;
    resetRequestCount = 0;
    fullReceiveCount = 0;
    noChangesSpiCountX = 0;
    noChangesSpiCountY = 0;
    noChangesSpiCountZ = 0;
}

void needAdxlRefresh()
{
    isNeedRefresh = true;
}
