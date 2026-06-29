#include "anglecalculator.h"
#include "fastmath.h"

//AngleCalculator::AngleCalculator()
//{

//}

//static int improoveAxe(int angle, int other)
//{
//    if(angle > 0 && other < 0)
//        return 18000 - angle;
//    if(angle < 0 && other < 0)
//        return -18000 - angle;
//    return angle;
//}

//Anglies AngleCalculator::calculate(const XYZ &t, int axes)
//{
//    int ggx2 = t.x*t.x;
//    int ggy2 = t.y*t.y;
//    int ggz2 = t.z*t.z;
//    int ka = FastMath::isqrt(ggy2 + ggz2);
//    int kb = FastMath::isqrt(ggx2 + ggz2);
//    int kg = FastMath::isqrt(ggx2 + ggy2);
//    if(ka == 0)
//        ka = 1;
//    if(kb == 0)
//        kb = 1;
//    if(kg == 0)
//        kg = 1;
//    int a = - FastMath::ataniDegreeMul1000(t.x * 10000 / ka) / 10;
//    int b = - FastMath::ataniDegreeMul1000(t.y * 10000 / kb) / 10;
//    int g = FastMath::ataniDegreeMul1000(t.z * 10000 / kg) / 10;
//    Anglies r;

//    if(axes == 0)
//        axes = (AxeZ << RollX) | (AxeZ << RollY) | (AxeX << RollZ);

//    r.ax = improoveAxe(a,chooseAxe(axes >> RollX,a,b,g));
//    r.ay = improoveAxe(b,chooseAxe(axes >> RollY,a,b,g));
//    r.az = improoveAxe(g,chooseAxe(axes >> RollZ,a,b,g));

//    return r;

//}


static int planeIncline(const XYZ &t, int axeDop)
{
    int a = t.x;
    int b = t.y;
    int e = t.z;
    switch(axeDop & MaskAxeDop){
    case AxeDopPlanIncUseX: a = t.z;        ; e = t.x; break;
    case AxeDopPlanIncUseY:        ; b = t.z; e = t.y; break;
    case AxeDopPlanIncUseZ:        ;        ;        ; break;
    case AxeDopRawGX: return t.x;
    case AxeDopRawGY: return t.y;
    case AxeDopRawGZ: return t.z;
    }

    unsigned int k = a*a + b*b;

    //=ATAN2(H135;КОРЕНЬ(F135^2+G135^2))*180/ПИ()
    //unsigned int k = x*x + y*y;
    //k <<= 6;
    k = FastMath::isqrt(k);
    int h = FastMath::atan2Mul100(k,e);
    if(e < 0)
        h = h - 18000;
    return h;
}


Anglies AngleCalculator::calculate(const XYZ &t, int axes)
{
    int a = FastMath::atan2Mul100(t.y,t.z);
    int b = FastMath::atan2Mul100(t.x,t.z);
    int c = FastMath::atan2Mul100(t.x,t.y);

    Anglies r;
    r.clear();

    if(axes == 0)
        axes = (AxeZ << RollX) | (AxeZ << RollY) | (AxeX << RollZ);

    switch((axes >> RollX)&MaskAxe){
    case AxeX: r.ax = a; break;
    case AxeY: r.ax = c + 18000; break;
    case AxeZ: r.ax = -b; break;
    case AxeD: r.ax = planeIncline(t, axes >> RollDopX); break;
    }
    switch((axes >> RollY)&MaskAxe){
    case AxeX: r.ay = -c - 9000; break;
    case AxeY: r.ay = b;  break;
    case AxeZ: r.ay = -a; break;
    case AxeD: r.ay = planeIncline(t, axes >> RollDopY); break;
    }
    switch((axes >> RollZ)&MaskAxe){
    case AxeX: r.az = b + 9000; break;
    case AxeY: r.az = a + 9000; break;
    case AxeZ: r.az = c; break;
    case AxeD: r.az = planeIncline(t, axes >> RollDopZ); break;
    }

    r.normirate();

    return r;
}

int AngleCalculator::chooseAxe(int number, const Anglies *n)
{
    return (number & MaskAxe) == AxeX ? n->ax : (number & MaskAxe) == AxeY ? n->ay : n->az;
}


void Anglies::clear()
{
    ax = 0;
    ay = 0;
    az = 0;
}

static int  oneAxeNormalize(int a)
{
    a = ((a + 360000) % 36000);
    if(a > 18000)
        a -= 36000;
    return a;
}

void Anglies::normirate()
{
    ax = oneAxeNormalize(ax);
    ay = oneAxeNormalize(ay);
    az = oneAxeNormalize(az);
//    ax = ((ax + 360000) % 36000);
//    ay = ((ay + 360000) % 36000);
//    az = ((az + 360000) % 36000);
//    if(ax > 18000)
//        ax -= 36000;
//    if(ay > 18000)
//        ay -= 36000;
//    if(az > 18000)
//        az -= 36000;
}
