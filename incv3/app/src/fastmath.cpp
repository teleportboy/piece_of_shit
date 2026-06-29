#include "fastmath.h"

#include <stdint.h>

FastMath::FastMath()
{

}



static int atanDiv2000positiveSmall(unsigned int x, unsigned int y)
{
    unsigned int x2 = x*x;
    unsigned int y2 = y*y;
    return -1  + 5748*x/y  -79*x2/y2  -497*x2/y*x/y*4/y  + 821*x2/y*x/y*x/y2; // = +-3 (0.03 град), kv = 1
    //return -12 + 5982 * x/y - 570 *x2/y2*2 - 342*x2/y*x/y2; // = +=13 (0.13), kv = 4.13
}

static int atanDiv2000positive(int x, int y)
{
    if(x <= y) return atanDiv2000positiveSmall(x,y);
    return 18000/2 - atanDiv2000positiveSmall(y,x);
}


int FastMath::atan2000(int x, int y)
{
    if(y>0){
        if(x>=0)
            return atanDiv2000positive(x,y);
        else
            return -atanDiv2000positive(-x,y);
    }else if (y<0){
        if (x>=0)
            return -atanDiv2000positive(x,-y) + 18000;
        else
            return atanDiv2000positive(-x,-y) - 18000;
    }
    else if (x > 0) return  18000/2;
    else if (x < 0) return -18000/2;
    else return 0;

}


int FastMath::isqrt(unsigned int x)
{
    uint32_t m, y, b;
    m = x < 0x1000000 ? 0x400000 : x < 0x10000000 ? 0x4000000 : 0x40000000;

    y = 0;
    int t;
    while (m != 0)
    {
        b = y | m;
        y >>= 1;
        t = static_cast<int>(x | ~(x - b))>>31; // -1, если x >= b, иначе 0
        x -= (b & t);
        y |= (m & t);
        m >>= 2;
    }
    return y;
}


int64_t FastMath::isqrtLong(int64_t v)
{
    uint64_t q = 0;
    uint64_t b = 1llu << 62;
    uint64_t r = v;
    for(; b > 0 && b > r; b >>= 2);
    while( b > 0 ) {
        uint64_t t = q + b;
        q >>= 1;
        if( r >= t ) {
            r -= t;
            q += b;
        }
        b >>= 2;
    }
    return q;
}

uint64_t FastMath::udiv64(uint64_t *n, uint32_t base)
{
    uint64_t rem = *n;
    uint64_t b = base;
    uint64_t res = 0, d = 1;
    uint32_t high = rem >> 32;
    if (high >= base) {
        high /= base;
        res = static_cast<uint64_t>(high) << 32;
        rem -= static_cast<uint64_t>(high)*base << 32;
    }
    while(b > 0 && b < rem) {
        b = b+b;
        d = d+d;
    }
    do {
        if (rem >= b) {
            rem -= b;
            res += d;
        }
        b >>= 1;
        d >>= 1;
    } while (d);
    //rem - остаток
    return res;
}

int FastMath::ataniDegreeMul1000(int x10000)
{
    if(x10000 < 0)
        return -ataniDegreeMul1000(-x10000);
    if(x10000 > 10000)
        return 90000 - ataniDegreeMul1000(100000000 / x10000);

    int sp = 0;
    while(x10000 > 2618) {
        sp += 30000;
        //x10000 = (x10000 * 173205 - 1000000000) / (x10000 * 10 + 173205);
        x10000 = (x10000 * 138564 - 800000000) / ((x10000 << 3) + 138564);
    }

    int a;
    if(x10000 == 0){
        a = sp;
    }else{
        //x -2800 ... 2800

        //int a =  sp + ((1922313315 / (x10000 * 10 + 1408781200 / x10000 )) * 1000 / 6  + (34558*x10000) / 100 - (((x10000*x10000)>>4)*x10000) / 1000 * 473 / 100000 + 240) / 100;
        //int a =  sp + ((2563084420 / (x * 8 + 1127024960 / x )) * 128  + (56620*x) / 128 - (((x*x)>>4)*x) / 1024 * 813 / 131072 + 307) / 128;
        //a =  sp + ((((2563084420 / ((x10000 << 3) + 1127024960 / x10000 )) << 7)  + ((56620*x10000) >> 7) - ((((((x10000*x10000)>>4)*x10000) >> 10) * 813) >> 17) + 307)  >> 7);
        a =  sp + ((((1281542210 / ((x10000 << 2) + 563512480 / x10000 )) << 7)  + ((56620*x10000) >> 7) - ((((((x10000*x10000)>>4)*x10000) >> 10) * 813) >> 17) + 307)  >> 7);
    }

    return a;
}

static inline int my_max(int a, int b){return a < b ? b : a;}
static inline int my_min(int a, int b){return a < b ? a : b;}
static inline int my_abs(int a){return a < 0 ? -a : a;}

int FastMath::atan2Mul1000(int y, int x)
{
    if(x == 0 && y== 0){
        return 0;
    }

    int xx = my_abs(x);
    int yy = my_abs(y);

    while(xx >= 32768 || yy >= 32768){
        x >>= 2;
        y >>= 2;
        xx >>= 2;
        yy >>= 2;
    }

    long long int a = (my_min(xx,yy) << 15) / my_max(xx,yy);
    int r = (((((((((-1363994 * a * a + 5018188131074048) >> 15) * a >> 16) * a >> 17) - 39366480992) * a >> 16) * a >> 16) * a >> 18 ) + a * 114592) >> 16;

    if (yy > xx) r = 90000  - r;
    if (x < 0)   r = 180000 - r;
    if (y < 0)   r =        - r;

    return r;
}

int FastMath::atan2Mul100(int y, int x)
{
    if(x == 0 && y== 0){
        return 0;
    }

    int xx = my_abs(x);
    int yy = my_abs(y);

    while(xx >= 32768 || yy >= 32768){
        x >>= 2;
        y >>= 2;
        xx >>= 2;
        yy >>= 2;
    }

    long long int a = (my_min(xx,yy) << 15) / my_max(xx,yy);
    //int r = (((((((((-272799 * a * a + 1003637626214810) >> 15) * a >> 16) * a >> 17) - 7873296198) * a >> 16) * a >> 16) * a >> 18 ) + a * 22918 + 65535) >> 17;
    //int r = (((((((((-558692136 * a * a + 2055449858493406706) >> (15+12)) * a >> 16) * a >> (17-6)) - 251945478349) * a >> (16+6)) * a >> 16) * a >> (18-5) ) + a * 366693 + 1048576) >> (16+5);
    int r = (((((((((-69836517 * a * a + 256931232311675838) >> 24) * a >> 16) * a >> 11) - 251945478349) * a >> 22) * a >> 16) * a >> 13 ) + a * 366693 + 1048576) >> 21;

    if (yy > xx) r = 9000  - r;
    if (x < 0)   r = 18000 - r;
    if (y < 0)   r =       - r;

    return r;

}


