#ifndef WDTTOOL_H
#define WDTTOOL_H

#ifdef __cplusplus
extern "C" {
#endif

enum FrameWatchdogConst{
    FastStartupMagicValue = 0x73678AE4
};

void frameWatchdogInit(void);
void frameWatchdogFeed(void);
void frameWatchdogWaitSafe(void);

extern volatile unsigned int wdtPeriodXaxa;

int frameWatchdogEqualCount(void);
void frameWatchdogHardReset(void);

#ifdef __cplusplus
}
#endif

#endif // WDTTOOL_H
