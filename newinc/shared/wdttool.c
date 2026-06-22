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
    LPC_GPIO_PORT->SET[0] = (1 << WDTBIT);
    LPC_GPIO_PORT->DIRSET[0] = 1UL << WDTBIT;
    //LPC_GPIO_PORT->SET[0] = (1 << WDTBIT);
    prevTick = tickVar;
    //LPC_GPIO_PORT->DIRSET[0] = 1UL << 1;
    //LPC_GPIO_PORT->SET[0] = (1 << 1);
}

void frameWatchdogFeed(void)
{
    unsigned int tick = tickVar;
    unsigned int diff = tick < prevTick ? 0xFFFFFFFF - prevTick + tick : tick - prevTick;
    if(diff < PERIODms){
        return;
    }
    LPC_GPIO_PORT->NOT[0] = (1 << WDTBIT);
    prevTick = tick;

    //LPC_GPIO_PORT->NOT[0] = (1 << 1);

    //volatile int u = 0;
    //for(volatile int i = 0;i<100000;i++)u--;

    //for(volatile int i = 0;i<10;i++);

    unsigned int v = LPC_GPIO_PORT->PIN[0];
    if(((v >> WDTBIT) ^ (v >> JTAGTRSTBIT)) & 1){
        equalCount = equalCount > 4 ? equalCount - 4 : 0;
    }else{
        equalCount++;
    }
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
