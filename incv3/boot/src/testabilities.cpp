#include "testabilities.h"
#include "chip.h"
#include "uart/uart.h"
#include <stdint.h>

TestAbilities::TestAbilities()
{

}


extern "C" void __vectors_start__(void);

void TestAbilities::test()
{
    uint32_t vtor = SCB->VTOR;
    uint32_t rema = LPC_SYSCTL->SYSMEMREMAP;

    u->printfn("VTOR=%X, MAP=%X. vector=%X", vtor, rema, &__vectors_start__);



    __disable_irq();




    __enable_irq();
}
