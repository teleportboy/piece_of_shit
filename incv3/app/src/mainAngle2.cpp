#include <string.h>
#include "adxl/spilpc.h"
#include "uart/armuart.h"
#include <uart/modbussimple.h>
#include "anglebus.h"
#include "angleconfig.h"
#include "chip.h"
#include "fastmath.h"
#include "measholder.h"
#include "uart/uart.h"
#include "initt/initializer.h"
#include "include/lpc824.h"
#include "adxl/adxl363.h"
#include "adxl/commons.h"
#include "uuid.h"
#include "wdttool.h"
#include "modbusangleconsts.h"

// ПОЛЕЗНОЕ:
// JLinkGDBServerCL.exe  -device LPC824M201 -speed 12000 -if SWD

// C:\Program Files (x86)\SEGGER\JLink_V618\JLink.exe
//-device LPC824M201 -speed 12000 -if SWD -CommanderScript   %{CurrentProject:NativePath}\jlinkload.jlink
//-device LPC824M201 -speed 12000 -if SWD -CommanderScript %{CurrentProject:NativePath}\jlinkload.jlink
#define RAMFUNC __attribute__ ((long_call, section (".ramfunctions")))

#define SYSTICKmicroseconds 50
#define SYSTICDIVMS (1000/SYSTICKmicroseconds)
#define SYSTICKvalue (30 * SYSTICKmicroseconds  )
extern "C" void __vectors_start__();
void uart0doEvery50ms();

volatile unsigned int tickVar=0;
int valPort=0;
static unsigned int preTickVar=0;
static int ledInc=0;
//static int ledMaskOn=400;
static int ledStartup=2000;

#define MledOff()      Chip_GPIO_SetPinOutHigh(LPC_GPIO_PORT, 0, 0)
#define MledOn()       Chip_GPIO_SetPinOutLow(LPC_GPIO_PORT, 0, 0)

extern bool isProto68;

int isLink = 0;
void morgLed()
{
    isLink = 3;
}

void inline ledOff()
{
    LPC_GPIO_PORT->SET[0] = (1 << 0);
}

void inline ledOn()
{
    LPC_GPIO_PORT->CLR[0] = (1 << 0);
}

void inline ledSet(bool isOn)
{
    if(isOn)
        ledOn();
    else
        ledOff();
}

//static void startupLed()
//{
//    ledStartup--;
//    if(ledStartup & 0x40){
//        ledOn();
//    }else{
//        ledOff();
//    }
//}



//static inline void doLed2()
//{
//    if(ledStartup){
//        startupLed();
//    }else{
//        if(++ledInc < ledMaskOn){
//            ledOff();
//        }else{
//            if(ledInc > 500)
//                ledInc = 0;
//            ledOn();
//        }
//        if(--okValueAdxl < 0){
//            okValueAdxl = 0;
//            ledMaskOn = 10;
//        }else{
//            ledMaskOn = isProto68 ? 200: 450;
//        }
//    }
//}

#define ENDINCLED 768
#define MORGINCLED 50

static void doLed()
{
    if(ledStartup){
        ledSet(--ledStartup & 0x40);
    }else{
        if(++ledInc >= ENDINCLED){
            ledInc = 0;
            if(isLink > 0)
                isLink--;
        }
        if(isProto68){
            ledSet(ledInc & 128);
        }else if(isLink){
            ledSet(ledInc > ENDINCLED - MORGINCLED || (ledInc > ENDINCLED - MORGINCLED*3 && ledInc < ENDINCLED - MORGINCLED*2));
        }else{
            ledSet(ledInc > ENDINCLED - MORGINCLED);
        }
    }
}




extern "C" RAMFUNC void SysTick_Handler(void)
{
    if(++preTickVar >= SYSTICDIVMS){
        tickVar++;
        preTickVar = 0;
        doLed();
    }
    uart0doEvery50ms();
}

void sleep(int ms)
{
    if(!ms)
        return;
    unsigned int tick0 = tickVar;
    unsigned int tick = tick0 + ms;
    for(;;){
        unsigned int t = tickVar;
        if(t < tick0)
            break;
        if(t > tick)
            break;
    }
}


void setupXTAL()
{

    //SystemInit2();

    Chip_Clock_EnablePeriphClock(SYSCTL_CLOCK_SWM);
    Chip_Clock_EnablePeriphClock(SYSCTL_CLOCK_IOCON);


    Chip_IOCON_PinSetMode(LPC_IOCON, IOCON_PIO8, PIN_MODE_INACTIVE);
    Chip_IOCON_PinSetMode(LPC_IOCON, IOCON_PIO9, PIN_MODE_INACTIVE);

    Chip_SWM_EnableFixedPin(SWM_FIXED_XTALIN);
    Chip_SWM_EnableFixedPin(SWM_FIXED_XTALOUT);

    volatile int i = 0;

    i+=2;

    Chip_SetupXtalClocking();
    LPC_GPIO_PORT->B[0][14] = 1;

    i++;



}


//////////////////////////////////////////////////////////////////////////


void setupUartPins()
{
    SWM_PINASSIGN0 = (0x0e << 0)  | //U0_TXD -> PIO0_14
                     (0x0b << 8)  | //U0_RXD -> PIO0_11
                     (0xff << 16) | //U0_RTS -> PIO0_15 . RTS should NOT be used as DE.
                     (0xff << 24);  //disable U0_DTS


    GPIO_DIR0 |= (1<<15);
    GPIO_B15 = 0;

}



void blinkLed(int durability, int stepHigh, int stepLow)
{
    for(int d = durability / (stepHigh+stepLow); --d>0;){
       ledOn();
       for(volatile int i=2000*stepHigh;--i>0;);
       ledOff();
       for(volatile int i=2000*stepLow;--i>0;);
    }
}

extern "C" void __base_RamShare(void);
void prepareFastReset()
{
    unsigned int *sharePtr = reinterpret_cast<unsigned int*>(&__base_RamShare);
    *sharePtr = FastStartupMagicValue;
}

void resetMe()
{
    frameWatchdogHardReset();
    for(volatile int i=0;i<10000;i++);
    SCB->AIRCR = 0x05FA0004;    //reset
}
void resetMeFast()
{
    prepareFastReset();
    resetMe();
}

void doRamReloc()
{
    uint32_t addr = reinterpret_cast<uintptr_t>(&__vectors_start__);

    //uint32_t stack = *reinterpret_cast<uint32_t*>(0x2400);
    //static uint32_t JumpAddress = *(uint32_t*) (0x2400 + 4);

//    if(addr != SCB->VTOR || LPC_SYSCTL->SYSMEMREMAP != 0x2 || addr != 0x2401){
//        blinkLed(5000,200,200);
//    }




    return;

    //u->printfn(" addr=%X",addr);

    __disable_irq();

    for(volatile int i=0;i<100;i++);

    LPC_SYSCTL->SYSMEMREMAP = 0x2;
    SCB->VTOR = addr;

    for(volatile int i=0;i<100;i++);

    __enable_irq();
}
static bool isBB = true;
static void wdtFeed()
{
    if(isBB){
    LPC_WWDT->FEED = 0xAA;
    LPC_WWDT->FEED = 0x55;
    //isBB = false;
    frameWatchdogFeed();
    //u->putch('-');
    }
}

void wdtOkSeed(bool isForce)
{
    static int skipWeak = 0;
    if(isForce)
        skipWeak = 6000;
    if(skipWeak > 0){
        skipWeak--;
        wdtFeed();
    }
}

void initWatchDog()
{
    frameWatchdogInit();
    Chip_Clock_EnablePeriphClock(SYSCTL_CLOCK_WWDT);
    Chip_SYSCTL_PowerUp(SYSCTL_SLPWAKE_WDTOSC_PD);
    Chip_Clock_SetWDTOSC(WDTLFO_OSC_1_05,64);   //15625 Hz
#define WDTIMP_PER_SECOND 4000
    LPC_WWDT->TC = WDTIMP_PER_SECOND*10;
    LPC_WWDT->MOD |= WWDT_WDMOD_WDEN | WWDT_WDMOD_WDRESET;
    wdtFeed();
}

void initSysTick()
{

}

void hardInit()
{
    SCB->VTOR = reinterpret_cast<uintptr_t>(&__vectors_start__);

    //initWatchDog();
    frameWatchdogInit();

    //LPC_USART0->TXDATA = static_cast<unsigned int>('#');
    //GPIO_B10 = 1;

//    systemInit();

//    SystemCoreClockUpdate();


//    //Chip_UART_Init(LPC_USART0);

    SwitchMatrix_Init(true);

    IOCON_Init();

    InputMux_Init();

//    Chip_Clock_EnablePeriphClock(SYSCTL_CLOCK_SWM);
//    Chip_GPIO_Init(LPC_GPIO_PORT);

//    //Chip_GPIO_SetPinDIROutput(LPC_GPIO_PORT, 0, 14);

//    // TODO: insert code here

//    setupXTAL();


    SystemCoreClockUpdate();

    SysTick_Config(SYSTICKvalue);   //30000 = 1ms = 1kHz, 3000 = 10kHz, 60 - 500kHz = ПРЕДЕЛ, порядок скорости вызова int ~ 1us;

}

void resetHardwareDefaut()
{
    u->printfn("Was flash=%x, uuid=%x",Uuid::instance()->getFirstConfigInt() & 0x7F,Uuid::instance()->getXorUUID() & 0x7F);
    sleep(100);

    MemConfig *cfg = AngleConfig::instance()->currentConfig();
    cfg->setDeafult();
    AngleConfig::instance()->saveConfig(RsConstMagic1,RsConstMagic2);

    for(;;){
        sleep(1000);
        u->puts("Write good firmware.\r\n");
        sleep(400);

        int myAddress = Uuid::instance()->getFirstConfigInt() & 0x7F;
        if(myAddress == 0 || myAddress==0x7F){
            myAddress = Uuid::instance()->getXorUUID() & 0x7F;
            if(myAddress == 0 || myAddress == 0x7F)
                myAddress = 1;
        }

        sleep(100);
        u->printfn("Adr=%x=%d",myAddress,myAddress);
        sleep(100);
    }
}

int main()
{
    __disable_irq();
    hardInit();
    setupUartPins();
    Uart::u0();
    SpiLpc spi;

    //__disable_irq();

    //blinkLed(3000, 5, 150);

    //doRamReloc();


    //for( int i=1 ;i;);
    // чистим pending-прерывания от бутлоадера (сами UART0/SysTick не трогаем)
    NVIC->ICPR[0] = 0xFFFFFFFFu;          // снять pending всех внешних IRQ
    SCB->ICSR = (1u << 25);               // PENDSTCLR: снять pending SysTick
    __enable_irq();
    //blinkLed(1000, 150, 10);

//    for(int i=0;;i++){
//        ledOn();
//        for(volatile int j=0;j<i;j++);
//        ledOff();
//        for(volatile int j=i;j<1000;j++);
//        if(i>1000)
//            i=0;
//        wdtFeed();
//    }


    wdtOkSeed(true);
    Uart::u0()->puts("An-");
    //blinkLed(1000, 200, 200);

//    for(;;){
//        blinkLed(500, 50, 50);
//        Uart::u0()->puts("AN-");
//        sleep(300);
//    }

    int myAddress = Uuid::instance()->getFirstConfigInt() & 0x7F;
    if(myAddress == 0 || myAddress==0x7F){
        myAddress = Uuid::instance()->getXorUUID() & 0x7F;
        if(myAddress == 0 || myAddress == 0x7F)
            myAddress = 1;
    }

    static FastMath m;

    u->hexByte(myAddress);
    sleep(3);


    //resetHardwareDefaut();

    //sleep(100);
    //u->puts("[: " __DATE__ " " __TIME__ " :] \r\n");
    
    if(AngleConfig::instance()->ensureValid()){
        u->puts("cfg-def\r\n");
    }

    adxlReset();
    u->puts(".");
    wdtFeed();


    static ModBusSimple bus(myAddress,RsConstBroadcatWeak);

    static AngleBus ab(&bus);

    sleep(10);
    wdtFeed();
    u->puts("\r\n");

#if 0
    for(;1;){
        for(int j=0;j<100;j++){sleep(10);wdtFeed();}
        printAdxlDebug();

        const MemConfig *cfg = AngleConfig::instance()->currentConfig();
        MeasHolder meas(cfg);


        u->printf("W: %d,%d,%d   \t",meas.rawG()->x,meas.rawG()->y,meas.rawG()->z);

        u->printf("D: %d,%d,%d\t",meas.direct()->ax/100,meas.direct()->ay/100,meas.direct()->az/100);

        u->printf("A: %d,%d,%d\t",meas.corrected()->ax/100,meas.corrected()->ay/100,meas.corrected()->az/100);

        u->printf("R: %d,%d,%d\t",meas.relative()->ax/100,meas.relative()->ay/100,meas.relative()->az/100);


        u->printfn("");
        wdtFeed();
    }
#endif






    ab.doWork();

}
