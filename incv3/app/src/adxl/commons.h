#ifndef COMMONS_H
#define COMMONS_H

#include <stdint.h>
#include "../include/lpc824.h"

#ifndef NULL
#define NULL ((void *)0)
#endif

#define F_CPU 12000000UL
#define UNUSED_ARG(x) ((void)x)


#define SINT_USART0_MB_TSX (1 << 0)
#define SINT_ADXL_X_UPDATED (1 << 1)
#define SINT_ADXL_Y_UPDATED (1 << 2)
#define SINT_ADXL_Z_UPDATED (1 << 3)

#define SetSoftwareInt(x) ((SoftwareInterruptsFlag |= x))
#define ClrSoftwareInt(x) ((SoftwareInterruptsFlag &= ~x))

#endif  // COMMONS_H
