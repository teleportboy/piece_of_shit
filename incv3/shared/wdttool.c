#include "wdttool.h"
#include "chip.h"

extern volatile unsigned int wdtPeriodXaxa;

void setFrameWdtPeriod(int period)
{
    wdtPeriodXaxa = period;
}
#define WDTBIT 10
#define PERIODms 100    //wdtPeriodXaxa //100
#define MINPERIODms 25  // (wdtPeriodXaxa / 2)
#define JTAGTRSTBIT 4

extern volatile unsigned int tickVar;

static char isInited = 0;
static unsigned int prevTick = 0;
unsigned int equalCount = 0;

void frameWatchdogInit(void)
{
    if(isInited)
        return;
    isInited = 1;
    // PIO0_10 -> WDI (TPS3823): GPIO-выход, начальный LOW, кормление toggl'ом
    *(volatile unsigned int *)0x40044020 = 0x00000000u;
    LPC_GPIO_PORT->DIRSET[0] = 1UL << WDTBIT;
    LPC_GPIO_PORT->CLR[0] = (1u << WDTBIT);
    prevTick = tickVar;
}

void frameWatchdogFeed(void)
{
    unsigned int tick = tickVar;
    unsigned int diff = tick < prevTick ? 0xFFFFFFFF - prevTick + tick : tick - prevTick;
    if(diff < PERIODms){
        return;
    }
    LPC_GPIO_PORT->NOT[0] = (1u << WDTBIT);   // toggle WDI
    prevTick = tick;

    // HW-version detection убран: PIO0_4 теперь INT1 (DRDY ISM330DLC)
}

void frameWatchdogWaitSafe(void)
{
    for(;;){
        frameWatchdogFeed();
        unsigned int tick = tickVar;
        unsigned int diff = tick < prevTick ? 0xFFFFFFFF - prevTick + tick : tick - prevTick;
        if(diff > MINPERIODms && (LPC_GPIO_PORT->PIN[0] & (1 << WDTBIT)))
            return;
    }
}

void frameWatchdogHardReset(void)
{
    for(int i=0;i<10000;i++){
        LPC_GPIO_PORT->NOT[0] = (1 << WDTBIT);
    }
}

int frameWatchdogEqualCount(void)
{
    return equalCount;
}
