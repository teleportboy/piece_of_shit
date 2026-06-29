#include <string.h>
#include <uart/armuart.h>
#include <uart/modbussimple.h>
#include "chip.h"
#include "uart/uart.h"
#include "initt/initializer.h"
#include "buslogic.h"
#include "flasher.h"
#include "renewlogic.h"
#include "testabilities.h"
#include "modbusconstant.h"
#include "lpc824.h"
#include "wdttool.h"

// ПОЛЕЗНОЕ:
// JLinkGDBServerCL.exe  -device LPC824M201 -speed 12000 -if SWD

// C:\Program Files (x86)\SEGGER\JLink_V618\JLink.exe
//-device LPC824M201 -speed 12000 -if SWD -CommanderScript   %{CurrentProject:NativePath}\jlinkload.jlink

#define RAMFUNC __attribute__ ((long_call, section (".ramfunctions")))

#define SYSTICKmicroseconds 50
#define SYSTICDIVMS (1000/SYSTICKmicroseconds)
#define SYSTICKvalue (30 * SYSTICKmicroseconds  )

volatile unsigned int tickVar = 0;
int valPort = 0;
static unsigned int preTickVar = 0;
void wdtFeed();

void inline ledOff()
{
#ifdef IN_ANGLE485
    LPC_GPIO_PORT->SET[0] = (1 << 0);
#endif
}

void inline ledOn()
{
#ifdef IN_ANGLE485
    LPC_GPIO_PORT->CLR[0] = (1 << 0);
#endif
}

void uart0doEvery50ms();

extern "C" RAMFUNC void SysTick_Handler(void)
{
    if(++preTickVar >= SYSTICDIVMS){
        tickVar++;
        preTickVar = 0;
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

extern "C" void __vectors_start__();

extern "C" void g_pfnVectorsRam();
extern "C" void __base_RamShare(void);


void doRamReloc()
{
    uint32_t addr = reinterpret_cast<uintptr_t>(&g_pfnVectorsRam);

    //u->printfn(" addr=%X",addr);

    __disable_irq();

    for(volatile int i=0;i<100;i++);

    LPC_SYSCTL->SYSMEMREMAP = 0x1;
    SCB->VTOR = addr;

    for(volatile int i=0;i<100;i++);

    __enable_irq();
}


//static uint32_t *spp,spaddress;

void realStart()
{
    typedef  void (*pFunction)(void);
    static pFunction Jump_To_Application = 0;


    uint32_t stack = *reinterpret_cast<uint32_t*>(0x2400);
    static uint32_t JumpAddress = *(uint32_t*) (0x2400 + 4);

    if(stack==0xFFFFFFFF || JumpAddress==0xFFFFFFFF){
        ledOff();
        //no prg... self reload
        u->putch('X');
        sleep(50);
        SCB->AIRCR = 0x05FA0004;    //reset
    }

    u->putch('$');
//    u->hexUint(JumpAddress);
//    u->putch('$');
    //u->printfn("S=%X.F=%X",stack,JumpAddress);
    sleep(50);

    //asm(" LDR     R0, stack ");
    //asm(" LDR     R13, [R0] ");

    wdtFeed();
    // frameWatchdogWaitSafe() пропущен: PIO0_10 open-drain, надёжного HIGH нет
    __disable_irq();
//    for(int i=0;i<1000;i++){
//        ledOn();
//        for(volatile int j=0;j<i;j++);
//        ledOff();
//        for(volatile int j=i;j<1000;j++);
////        if(i>1000)
////            i=0;
//        wdtFeed();
//    }

    SysTick->CTRL = 0;
    LPC_USART0->INTENCLR = UART_INTEN_TXRDY | UART_INTEN_RXRDY;

    LPC_SYSCTL->SYSMEMREMAP = 2;
    SCB->VTOR = 0x2400;

    // Jump to user application
    Jump_To_Application = (pFunction) JumpAddress;
    __set_MSP(stack);
    asm("mov R7,#186");
    Jump_To_Application();

    //SCB->AIRCR = 0x05FA0004;    //reset

    while(1);
}

void startApp()
{
    uint32_t stack = *reinterpret_cast<uint32_t*>(0x2400);
    static uint32_t JumpAddress = *(uint32_t*) (0x2400 + 4);

    if(stack==0xFFFFFFFF || JumpAddress==0xFFFFFFFF || JumpAddress < 0x2400 || JumpAddress > 0x8000){
        //no prg... self reload
        u->putch('x');
        sleep(50);
        SCB->AIRCR = 0x05FA0004;    //reset
    }

    u->putch('>');
//    u->hexUint(JumpAddress);
//    u->putch('$');
    //u->printfn("S=%X.F=%X",stack,JumpAddress);
    sleep(50);

#ifdef IN_ANGLE485
    frameWatchdogWaitSafe();
#endif


    unsigned int *sharePtr = reinterpret_cast<unsigned int*>(&__base_RamShare);
    *sharePtr = FastStartupMagicValue;
    SCB->AIRCR = 0x05FA0004;    //reset
}

int getA0();
int getA1();
int getA2();



void setupUartPins()
{
    SWM_PINASSIGN0 = (0x0e << 0)  | //U0_TXD -> PIO0_14
                     (0x0b << 8)  | //U0_RXD -> PIO0_11
                     (0xff << 16) | //U0_RTS -> PIO0_15 . RTS should be used as DE.
                     (0xff << 24);  //disable U0_DTS

//    GPIO_DIR0  |= (1 << 10); //PIO0_10 to output

#ifndef IN_ANGLE485
    GPIO_B10 = 0; //RE always should be 0. DON'T REMOVE!!!!!!!!!!
#endif
    GPIO_DIR0 |= (1<<15);
    GPIO_B15 = 0;

}
static bool isBB = true;
void wdtFeed()
{
    if(isBB){
        //isBB = false;
        LPC_WWDT->FEED = 0xAA;
        LPC_WWDT->FEED = 0x55;
    }
#ifdef IN_ANGLE485
    frameWatchdogFeed();
#endif
    //    }
}
void initWatchDog()
{
#ifdef IN_ANGLE485
    frameWatchdogInit();
#endif

#if 0
    Chip_Clock_EnablePeriphClock(SYSCTL_CLOCK_WWDT);
    Chip_SYSCTL_PowerUp(SYSCTL_SLPWAKE_WDTOSC_PD);
    Chip_Clock_SetWDTOSC(WDTLFO_OSC_1_05,64);   //15625 Hz
#define WDTIMP_PER_SECOND 4000
    LPC_WWDT->TC = WDTIMP_PER_SECOND*10;
    LPC_WWDT->MOD |= WWDT_WDMOD_WDEN | WWDT_WDMOD_WDRESET;
    wdtFeed();
#endif
}
void resetMe()
{
    SCB->AIRCR = 0x05FA0004;    //reset
}
//#include "syscon_8xx.h"
int main()
{

    // Read clock settings and update SystemCoreClock variable
    SystemCoreClockUpdate();


    //Chip_UART_Init(LPC_USART0);

    SwitchMatrix_Init(0);

    IOCON_Init();

    InputMux_Init();

    initWatchDog();

    ledOn();

    Chip_Clock_EnablePeriphClock(SYSCTL_CLOCK_SWM);
    //Chip_GPIO_Init(LPC_GPIO_PORT);

    //Chip_GPIO_SetPinDIROutput(LPC_GPIO_PORT, 0, 14);


    setupXTAL();

    //SCB->VTOR = (uint32_t)(&__vectors_start__);
    //LPC_SYSCTL->SYSMEMREMAP;



    SystemCoreClockUpdate();

    SysTick_Config(SYSTICKvalue);   //30000 = 1ms = 1kHz, 3000 = 10kHz, 60 - 500kHz = ПРЕДЕЛ, порядок скорости вызова int ~ 1us;


    __enable_irq();

//    ArmUart a(0,0,0,0,0,0);
//    a.getch();
//    a.kbhit();
//    a.putch(1);
//    a.sendBreak();
//    a.readyCount();
//    a.tick();
//    a.uartInterrupt0();

    doRamReloc();


    Uart::u0();
#ifdef IN_ANGLE485
    setupUartPins();
    LPC_GPIO_PORT->DIRSET[0] = 1UL << 0;

#endif

    Flasher flash;
    int myAddress = 1;

    myAddress = flash.getFirstConfigInt() & 0x7F;
    if(myAddress == 0 || myAddress==0x7F){
        myAddress = flash.getXorUUID() & 0x7F;
        if(myAddress == 0 || myAddress == 0x7F)
            myAddress = 1;
    }

    ModBusSimple modBus(myAddress, MB_BROADKAST_WEAK);

    //u->printfn("My addr = %d. xor=%d, first=%d",myAddress,flash.getXorUUID(),flash.getFirstConfigInt());
    BusLogic logic(&modBus);

    unsigned int *sharePtr = reinterpret_cast<unsigned int*>(&__base_RamShare);
    bool isFastStart = *sharePtr == FastStartupMagicValue;

    if(isFastStart){
        Uart::u0()->puts("start-") ;
        u->hexByte(myAddress);
    }else{
        Uart::u0()->puts("Hi.BOOT-");
        u->hexByte(myAddress);
    }
    u->puts(".\r\n");


    ledOn();

//    for(;0;){
//        wdtFeed();
//    }


#if 0
    for(int i=0;i<30;i++){
        ledOff();
        sleep(20+5*i);
        ledOn();
        int y = 100-5*i;
        if(y<5)
            y=5;
        sleep(y);
    }

    int hh=0;
    for(int i=0;;i++){
        ledOff();
        sleep(100);
        ledOn();
        sleep(5);
        u->putch(0xAA);
        if(i%30==0){
            wdtFeed();
            u->putch('0' + (hh++)%10);
            u->puts("Test-Тест\r\n");
            /*u->putch(0);
            u->putch(255);
            u->putch(0xAA);
            u->putch(0x55);*/
            sleep(50);
        }
    }
#endif
    // while(1);
    sleep(50);

    if(isFastStart){
        *sharePtr = 1;
        realStart();
    }
    *sharePtr = 3;

    logic.doWork();   // штатный цикл загрузчика: окно приёма команд/обновления (кормит WDT), затем переход
    u->putch('%');

    ledOff();

    realStart();

#ifdef IN_ANGLE485
    frameWatchdogWaitSafe();
#endif
    resetMe();

    for(;;);

    return 0;
}
