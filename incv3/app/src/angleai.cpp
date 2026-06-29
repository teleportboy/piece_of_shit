#include "angleai.h"
#include "modbusangleconsts.h"
#include <cstring>
#include "adxl/adxl363.h"
#include "angleaiproto.h"


#define IS_REDUSE 0

extern volatile unsigned int tickVar;
enum ConstantsAi{
    CellCount = sizeof(AngleAi::data)/sizeof(AngleAi::data[0]),
    StreamPackSize = 64,
    StreamPackSizeMask = StreamPackSize - 1,
    StreamCountOfPacks = CellCount / StreamPackSize,
};

static_assert(StreamPackSize == 1<<4 || StreamPackSize == 1<<5 || StreamPackSize == 1<<6 || StreamPackSize == 1<<7 || StreamPackSize == 1<<8 , "WrongStreamPackSize");

AngleAi::AngleAi()
{
    static_assert(CellCount == RegAiDataLast - RegAiDataBegin + 1,"Wrong size of memory");
    memset(args,0,sizeof(args));
    memset(data,0,sizeof(data));
}

void AngleAi::checkStart()
{
    if(m_mode == 1){
        if(cmd){
            start();
        }else{
            done();
            m_mode = 0;
        }
    }else if(m_mode == 2){
        process();
    }
}

bool AngleAi::isActive() const
{
    return m_mode >= 1 && m_mode <= 2;
}

//void AngleAi::incrementCurrentStreamPackNumber()
//{
//    currentStreamPackNumber = (currentStreamPackNumber+1) % StreamCountOfPacks;
//}

int AngleAi::startIndexForCurrentStream() const
{
    return currentStreamPackNumber * StreamPackSize;
}

void AngleAi::wdtFill()
{
    m_filledSilientPacks = 0;
}

//int AngleAi::getCurrentReadPack()
//{
//    m_filledSilientPacks = 0;
//    if(currentStreamPackNumber == (readyStreamPackNumber+1 % StreamCountOfPacks)){
//        return (currentStreamPackNumber + StreamCountOfPacks - 1) % StreamCountOfPacks;
//    }
//    return currentStreamPackNumber;
//}

void AngleAi::start()
{
#if IS_REDUSE
    m_mode = 3;
#else
    resultCode = 0;
    resultLen = 0;
    memset(data,0,sizeof(data));
    index = 0;
    if(cmd == CmdFillG || cmd == CmdStreamG){
        sequence |= 1;
        workFillGPrepare();
        m_mode = 2;
        process();
    }else{
        m_mode = 3;
    }
#endif
}

void AngleAi::done()
{
    sequence++;
    resultLen = index;
    m_mode = 3;
}

void AngleAi::process()
{
    if(cmd == CmdFillG || cmd == CmdStreamG){
        workFillGProcess();
    }else{
        done();
    }
}

void AngleAi::workFillGPrepare()
{
#if !IS_REDUSE
    m_firstSeq = m_currSeq = 0;
    memset(&m_prevG,0,sizeof(m_prevG));
    //LongWord w;
    //w.tick.kind = 0;
    //w.tick.tick = tickVar;
    //data[index++] = w.raw;
    index = 0;
    m_filledSilientPacks = 0;
    currentStreamPackNumber = 0;
    readyStreamPackNumber = 0;
#endif
}

extern uint32_t debugZaprosCount;
void AngleAi::workFillGProcess()
{
#if !IS_REDUSE
    XYZ g;//sign + 12 bit (13 bit)
    auto seq = adxlGetXYZraw(g);
    if(m_currSeq && seq == m_currSeq)
        return;
    m_currSeq = seq;
    if(!m_firstSeq)
        m_firstSeq = m_currSeq;
    //g.z = seq & 2047;
    //g.y = debugZaprosCount & 2047;

    if(index < CellCount && (cmd == CmdFillG || m_filledSilientPacks < StreamCountOfPacks)){
        XYZ diff;
        diff.x = g.x - m_prevG.x;
        diff.y = g.y - m_prevG.y;
        diff.z = g.z - m_prevG.z;
        m_prevG = g;

        int inPackIndex = index & StreamPackSizeMask;
        //0-tick, 1,2,3 - xyz full....(diff+full)... 63-tick. (if full not fit - replaceTick)

        bool isDiffFit = diff.x < 15 && diff.x > -15 && diff.y < 15 && diff.y > -15 && diff.z < 15 && diff.z > -15;

        int afterPackIndex = isDiffFit ? inPackIndex + 1 : inPackIndex + 3;

        if(inPackIndex == 0){
            placeTick();
            placeFull(g);
        }else if(inPackIndex == 63 || afterPackIndex > 63){
            for(;inPackIndex != 1 && inPackIndex != 64;inPackIndex++){
                placeTick();
            }
            //endof pack. start new
            m_filledSilientPacks++;
            if(index < CellCount || cmd == CmdStreamG){
                readyStreamPackNumber = (index - 1) / StreamPackSize;
                index = index % CellCount;

                if(cmd == CmdStreamG){
                    placeTick();
                    placeFull(g);
                }else{
                    if(isDiffFit){
                        placeDiff(diff);
                    }else{
                        placeFull(g);
                    }
                }
            }else{
                resultCode = m_firstSeq - m_currSeq;
                done();
            }


        }else if(isDiffFit){
            placeDiff(diff);
        }else{
            placeFull(g);
        }

    }else{
        resultCode = m_firstSeq - m_currSeq;
        done();
    }
#endif
}

void AngleAi::placeTick()
{
#if !IS_REDUSE
    LongWord w;
    w.tick.kind = 0;
    w.tick.tick = tickVar;
    data[index++] = w.raw;
#endif
}

void AngleAi::placeDiff(const XYZ &diff)
{
#if !IS_REDUSE
    LongWord w;
    w.change.code = 1;
    w.change.xx = diff.x;
    w.change.yy = diff.y;
    w.change.zz = diff.z;
    data[index++] = w.raw;
#endif
}

void AngleAi::placeFull(const XYZ &full)
{
#if !IS_REDUSE
    LongWord w;
    w.full.code = 0;
    w.full.type = 1;
    w.full.value = full.x;
    data[index++] = w.raw;
    w.full.type = 2;
    w.full.value = full.y;
    data[index++] = w.raw;
    w.full.type = 3;
    w.full.value = full.z;
    data[index++] = w.raw;
#endif
}
