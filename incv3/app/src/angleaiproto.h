#ifndef ANGLEAIPROTO_H
#define ANGLEAIPROTO_H

#include <cmath>
#include <stdint.h>

// 001zzzzzzzzzzzzz  010zzzzzzzzzzzzz 011zzzzzzzzzzzzz  - FULL (+-)
// 1xxxxxyyyyyzzzzz - CHANGE (+-)
// 000xxxxxxxxxxxxx - tick
union LongWord{
    uint16_t raw;
    struct {
        int16_t  zz:5;
        int16_t  yy:5;
        int16_t  xx:5;
        uint16_t code:1;        // = 1
    } change;
    struct {
        int16_t  value:13;
        uint16_t type:2;        // = 1,2,3 for x,y,z
        uint16_t code:1;        // = 0
    } full;
    struct {
        uint16_t tick:13;       //max 8191
        uint16_t kind:3;        // = 0
    } tick;
};

constexpr inline int maxSignInt(int a, int b){return a >= b ? a : b;}
constexpr inline int minSignInt(int a, int b){return a >= b ? b : a;}
constexpr inline int std_abs(int a){return a >= 0 ? a : -a;}


struct TickXyz{
    TickXyz() = default;
    constexpr TickXyz(int _x,int _y, int _z):tick(0),x(_x),y(_y),z(_z){}
    int tick = 0;
    int x = 0;
    int y = 0;
    int z = 0;

    inline constexpr int algMax()const{return x > y ? x > z ? x : z : y > z ? y : z;}
    inline constexpr int algSum()const{return x+y+z;}
    inline constexpr int modulSum()const{return std_abs(x)+std_abs(y)+std_abs(z);}
    inline TickXyz &operator+=(const TickXyz &o){x+=o.x;y+=o.y;z+=o.z;return *this;}
    inline TickXyz &operator/=(int c){x/=c;y/=c;z/=c;return *this;}
    inline void clear(){tick=0;x=0;y=0;z=0;}
    inline void setMax(const TickXyz &o){x=maxSignInt(x,o.x);y=maxSignInt(y,o.y);z=maxSignInt(z,o.z);}
    inline void setMin(const TickXyz &o){x=minSignInt(x,o.x);y=minSignInt(y,o.y);z=minSignInt(z,o.z);}
    inline constexpr TickXyz operator-(const TickXyz &o) const{return TickXyz{x-o.x,y-o.y,z-o.z};}
    inline constexpr TickXyz operator+(const TickXyz &o) const{return TickXyz{x+o.x,y+o.y,z+o.z};}
    inline constexpr TickXyz operator/(const int c) const{return TickXyz{x/c,y/c,z/c};}

    inline constexpr TickXyz abs() const{return TickXyz{static_cast<int>(std_abs(x)),static_cast<int>(std_abs(y)),static_cast<int>(std_abs(z))};}

};

#ifdef QT_CORE_LIB
#include <QDebug>
QDebug operator<<(QDebug debug, const TickXyz &c);
#endif




#endif // ANGLEAIPROTO_H
