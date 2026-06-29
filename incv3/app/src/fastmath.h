#pragma once

#include <stdint.h>

class FastMath
{
public:
    FastMath();

    // на входе x,y от -2048 до + 2048
    // на выходе угол град*100 (return santiDegrees)
    //целочислнная через 8 делений 10 умножений, дает +-0.03 град.
    //целочислнная через 4 делений, 7 умножений, дает +-0.13 град.
    static int atan2000(int x, int y);

    static int isqrt(unsigned int x);

    //на входе +-40000000. вход надо умножать на 10000
    //на выходе градусы умноженные на тысячу
    //погрешность до 10 единиц (то есть при делении на 10 выхода - погрешность 0.01 градуса)
    static int ataniDegreeMul1000(int x10000);


    static int atan2Mul1000(int y, int x);
    static int atan2Mul100(int y, int x);
    static int64_t isqrtLong(int64_t v);
    static uint64_t udiv64(uint64_t *n, uint32_t base);
};
