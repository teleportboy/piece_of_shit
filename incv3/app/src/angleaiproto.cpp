#include "angleaiproto.h"

#ifdef QT_CORE_LIB
QDebug operator<<(QDebug debug, const TickXyz &c)
{
    QDebugStateSaver saver(debug);
    debug.nospace() << '(' << c.x << " " << c.y << " " << c.z << ')';

    return debug;
}
#endif
