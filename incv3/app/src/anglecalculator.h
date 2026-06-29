#ifndef ANGLECALCULATOR_H
#define ANGLECALCULATOR_H

#include "adxl/adxltypes.h"

struct Anglies{
    //углы * 100.
    int ax;
    int ay;
    int az;

    void clear();
    void normirate(); // от -17999 до +18000
};

//!AxeChoose axe Affect bits:
// XXYYZZ00 xxxxyyyy zzzz0000 00000000
// XX,YY,ZZ
//   - 0,1,2 - from axe angle
//   - 3 - special. Use xxxx,yyyy,zzzz values
// xxxx,yyyy,zzzz
//   - 0 - planIncline Use X plane Axe
//   - 1 - planIncline Use Y plane Axe
//   - 2 - planIncline Use Z plane Axe

enum AxeChoose{
    AxeX = 0,
    AxeY = 1,
    AxeZ = 2,

    AxeD = 3,

    RollX = 0,
    RollY = 2,
    RollZ = 4,

    MaskAxe = 3,
    MaskAllAxes = 63,

    RollDopX = 6,
    RollDopY = 9,
    RollDopZ = 12,
    MaskAxeDop = 7,

    AxeDopPlanIncUseX = 0,
    AxeDopPlanIncUseY = 1,
    AxeDopPlanIncUseZ = 2,
    AxeDopRawGX = 4,
    AxeDopRawGY = 5,
    AxeDopRawGZ = 6,
};


class AngleCalculator
{
public:
    //AngleCalculator();

    static Anglies calculate(const XYZ &t, int axes);

    static int chooseAxe(int number, const Anglies *n);
};

#endif // ANGLECALCULATOR_H
