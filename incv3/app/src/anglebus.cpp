#include "anglebus.h"
#include "uart/uart.h"
#include "modbusangleconsts.h"
#include "angleconfig.h"
#include "measholder.h"
#include "uuid.h"
#include "wdttool.h"

#define IS_REDUSE 0

#define DEBUG 0

#if DEBUG
#define DEBUG_MUL 10000
#define DBG(a) a
#else
#define DEBUG_MUL 1
#define DBG(a)
#endif

extern volatile unsigned int tickVar;
void sleep(int);
void resetMe();
void resetMeFast();
bool isProto68 = false;
void wdtOkSeed(bool isForce);

AngleBus::AngleBus(ModBusSimple *bus):
    m_bus(bus)
{

}
//static int uartLog = 31;
void AngleBus::doWork()
{
    clearTick();
    m_bus->setWeakBroadcast(RsConstBroadcatWeak);

    m_is68 = AngleConfig::instance()->currentConfig()->protocol == 'A';
    unsigned int startupTick = tickVar;

    for(;;){
        adxlDoWork();
        processCmds();
        m_ai.checkStart();

        if(m_isNeedFastReboot){
            m_isNeedFastReboot = false;
            sleep(50);
            resetMeFast();
        }

        if(m_isNeedBoot){
            m_isNeedBoot = false;
            sleep(50);
            resetMe();
        }
        if(m_isRefresh){
            m_isRefresh = false;
            //clearWdtAdxl();
            //setAdxlConfigCtl();
            //clearWdtAdxl();
            needAdxlRefresh();
        }

        if(m_tickEnd){
            if(tickVar>m_tickEnd){
                m_tickEnd = 0;
                sleep(50);
                resetMe();
            }
        }
        if(m_isNewRs){
            m_isNewRs = false;
            startNewRs();
            m_isRsChanged = false;
        }

        restartIfBad();
    }
}

unsigned int AngleBus::tick() const
{
    return tickVar - m_startTick;
}

void AngleBus::reduceSilient()
{
    if(m_silientTicks){
        if(!m_prevTickForSilient)
            m_prevTickForSilient = tickVar;
        unsigned int t = tickVar;
        unsigned int diff = t - m_prevTickForSilient;
        m_prevTickForSilient = t;
        if(diff > 1000){
            diff = 1;
        }
        m_silientTicks -= diff;

        if(m_silientTicks < 0)
            m_silientTicks = 0;
    }
}

#define GET16(arr) ((static_cast<unsigned int>(static_cast<unsigned char>((arr)[0]))<<8) | static_cast<unsigned char>((arr)[1]) )
#define GET8(arr) (static_cast<unsigned int>(static_cast<unsigned char>((arr)[0])))

unsigned int dbgVal = 0;
void morgLed();
void AngleBus::processCmds()
{
    reduceSilient();

    int len = m_bus->getPackLen();
    if(!len){
        sleep(m_ai.isActive() ? 1 : 10);
        wdtOkSeed(false);
        return;
    }
    m_isSilientUniqEqual = false;

    const char *pack = m_bus->extractPack();
    wdtOkSeed(true);

    int id = pack[0];
    int func = pack[1];
    int addr = GET16(pack+2);

    //u->printfn("[recv: %d %d %X]",id,func, addr);

    //ChangeId ans(m_bus,id);
    m_bus->setAnswerId(id);

    morgLed();

    bool isWasSilient = m_silientTicks;
    bool isAntiSilient = !m_silientTicks || (addr >= RegMyId && addr <= RegSleepUniqFirst4);

    switch(func){
    case 0x03: //fall
    case 0x04:
        if(!m_silientTicks){
            readReg(func,addr,GET16(pack+4));
        }
        break;
    case 0x06:
        if(!m_silientTicks){
            int res = writeReg(addr,GET16(pack+4));
            if(res >= 0){
                m_bus->sendAknPack(0x6, addr, res);
            }
        }break;
    case 0x10:
        if(isAntiSilient){
            int cnt = GET16(pack+4);
            int n = pack[6];
            if(n != cnt*2){
                if(!m_silientTicks)
                    m_bus->sendError(0x6, ModBusSimple::ErrHardFault);
            }else{
                int res = 0;
                for(int i = 0; i < cnt; i++){
                    res = writeReg(addr + i,GET16(pack + 7 + i + i));
                    if(res < 0)
                        break;
                }
                if(res >= 0){
                    if(!m_silientTicks || !isWasSilient || m_isSilientUniqEqual)
                        m_bus->sendAknPack(0x10, addr, cnt);
                }
            }
        }break;
    default: m_bus->sendError(0x6, ModBusSimple::ErrUnknownFuncCode); break;
    }

    m_bus->clearRxAfterTx();

    if(m_setNewAddressAfterAnswer){
        m_bus->setId(m_setNewAddressAfterAnswer);
        m_setNewAddressAfterAnswer = 0;
    }
}


void AngleBus::clearTick()
{
    m_startTick = tickVar;
}



void AngleBus::startBootloader()
{
    m_isNeedBoot = true;
}

void AngleBus::readReg(int func, int address, int count)
{
    bool isErr = false;
    m_bus->partStart(func);
    int addr = address;

    const MemConfig *cfg = AngleConfig::instance()->currentConfig();
    MeasHolder meas(cfg);

    int currentAiNumber = -1;

    for(int i=0;i<count;i++,addr++){
        RsRegisters subaddr = static_cast<RsRegisters>(addr);
        if(addr >=RegUniqIdBegin && addr <= RegUniqIdEnd)
            subaddr = RegUniqIdBegin;
        if(addr >= RegConfigFlashBegin && addr <= RegConfigFlashEnd)
            subaddr = RegConfigFlashBegin;
        if(subaddr == RegAngle001X && isAdxlBegin()){
            isErr = true;
            break;
        }
        if(addr >=RegSilientUniqStart && addr < RegSilientUniqTime)
            subaddr = RegSilientUniqStart;
        if(addr >= RegAiDataBegin && addr <= RegAiDataLast)
            subaddr = RegAiDataBegin;

        if(addr >= RegAiStreamAddressArray && addr <= RegAiStreamPackDataLast && currentAiNumber < 0){
            currentAiNumber = addr + 1;
            m_ai.currentStreamPackNumber = addr - RegAiStreamAddressArray;
            subaddr = RegAiStreamPrevNumber;
        }else if(addr >= RegAiStreamAddressArray && addr <= RegAiStreamPackDataLast && currentAiNumber >= 0){
            if(addr - currentAiNumber < 64)
                subaddr = RegAiStreamPackDataLast;
            else
                subaddr = RegAiStreamPackReady;
        }


        int res = 0;

        switch(subaddr){
        case RegSetIdIfUniq:
            sleep(((Uuid::instance()->getUUID().uraw[8] ^ Uuid::instance()->getXorUUID())) & 0xF);
            //fall-through
        case RegId:                //fall-through
        case RegIdStd:             //fall-through
        case RegIdAny:             //fall-through
        case RegMyId:              res = m_bus->getId();                break;

        case RegSetSilient:        res = m_bus->getWeakBroadcast()?1:0; break;
        case RegVersion:           res = RsConstAngleVersion;           break;
        case RegAngle001X:         res = meas.relative()->ax;           break;
        case RegAngle001Y:         res = meas.relative()->ay;           break;
        case RegAngle001Xy:        res = meas.relative()->az;           break;
        case RegTemperature:       res = meas.temperatureCorrected();   break;
        case RegAngleX:            res = meas.relative()->ax/100;       break;
        case RegAngleY:            res = meas.relative()->ay/100;       break;
        case RegAngleZ:            res = meas.relative()->az/100;       break;
        case RegTick_L:            res = tickVar & 0xffff;              break;
        case RegTick_H:            res = (tickVar>>16) & 0xffff;        break;
        case RegRawGX:             res = meas.rawG()->x;                break;
        case RegRawGY:             res = meas.rawG()->y;                break;
        case RegRawGZ:             res = meas.rawG()->z;                break;
        case RegRawT:              res = meas.rawG()->t;                break;
        case RegConstG1:           res = cfg->scaleForG;                break;
        case RegSensorGLevel:      res = cfg->scaleForG;                break;
        case RegScaleG:            res = 2048 / (cfg->scaleForG ? cfg->scaleForG : 2); break;
        case RegStatMinGX:         res = meas.statMin()->x;             break;
        case RegStatMaxGX:         res = meas.statMax()->x;             break;
        case RegStatJitGX:         res = meas.statJit()->x;             break;
        case RegStatMinGY:         res = meas.statMin()->y;             break;
        case RegStatMaxGY:         res = meas.statMax()->y;             break;
        case RegStatJitGY:         res = meas.statJit()->y;             break;
        case RegStatMinGZ:         res = meas.statMin()->z;             break;
        case RegStatMaxGZ:         res = meas.statMax()->z;             break;
        case RegStatJitGZ:         res = meas.statJit()->z;             break;
        case RegStatMinGT:         res = meas.statMin()->t;             break;
        case RegStatMaxGT:         res = meas.statMax()->t;             break;
        case RegStatJitGT:         res = meas.statJit()->t;             break;
        case RegStatCount:         res = meas.statCount();              break;
        case RegAbsoluteAngleX:    res = meas.direct()->ax;             break;
        case RegAbsoluteAngleY:    res = meas.direct()->ay;             break;
        case RegAbsoluteAngleZ:    res = meas.direct()->az;             break;
        case RegConfigSaveCount:   res = cfg->saveSequence;             break;
        case RegUniqXored:         res = Uuid::instance()->getXorUUID();            break;
        case RegUniqIdBegin:       res = Uuid::instance()->getUUID().uraw[addr - RegUniqIdBegin]; break;
        case RegUniqIdEnd:         res = 0;                             break;
        case RegSilientUniqStart:  res = Uuid::instance()->getUUID().uraw[addr - RegSilientUniqStart]; break;
        case RegSilientUniqTime:   res = m_silientTicks;                break;
        case RegSleepUniqXor4:     res = Uuid::instance()->getXorUUID(); sleep(res >> 3); break;
        case RegSleepUniqFirst4:   res = Uuid::instance()->getUUID().uraw[0]; sleep(res >> 3); break;
        case RegAdxlStarts:        res = adxlStartsCount();             break;
        case RegHardwareVersion:   res = frameWatchdogEqualCount() > 10 ? 1 : 2; break;
        case RegFastReboot:        res = frameWatchdogEqualCount();     break;

        case RegCoefTOffset:       res = cfg->offsetT;                  break;
        case RegCoefTMul:          res = cfg->mulT;                     break;
        case RegCoefTDiv:          res = cfg->divT;                     break;
        case RegOffsetAngle001X:   res = cfg->offsetAngleX;             break;
        case RegOffsetAngle001Y:   res = cfg->offsetAngleY;             break;
        case RegOffsetAngle001Z:   res = cfg->offsetAngleZ;             break;
        case RegSetThisZerro:      res = cfg->offsetAngleX || cfg->offsetAngleY || cfg->offsetAngleZ; break;
        case RegSetAutoSendMs:     res = cfg->autoSendMs;               break;
        case RegSensorFrequency:   res = cfg->sensorFrequency;          break;
        case RegSensorHalfFilter:  res = cfg->isSensorHalfFilter;       break;
        case RegFilterExp:         res = cfg->filterExp;                break;
        case RegSensorReset:       res = 0;                             break;
        case RegSwapXy:            res = cfg->isSwapXY;                 break;
        case RegInvertAngleX:      res = cfg->isInvertX;                break;
        case RegInvertAngleY:      res = cfg->isInvertY;                break;
        case RegInvertAngleZ:      res = cfg->isInvertZ;                break;
        case RegMulAngleX:         res = cfg->mulAngleX;                break;
        case RegMulAngleY:         res = cfg->mulAngleY;                break;
        case RegAxeAffect:         res = cfg->axeAffect;                break;
        case RegDivAngleX:         res = cfg->divAngleX;                break;
        case RegDivAngleY:         res = cfg->divAngleY;                break;
        case RegAxeSwap:           res = cfg->axeSwap;                  break;
        case RegRawZerroX:              res = cfg->rawZerroX;                         break;
        case RegRawZerroY:              res = cfg->rawZerroY;                         break;
        case RegRawZerroZ:              res = cfg->rawZerroZ;                         break;
        case RegRawAnisotropyXPositive: res = cfg->rawAnisotropyXPositive;            break;
        case RegRawAnisotropyXNegative: res = cfg->rawAnisotropyXNegative;            break;
        case RegRawAnisotropyYPositive: res = cfg->rawAnisotropyYPositive;            break;
        case RegRawAnisotropyYNegative: res = cfg->rawAnisotropyYNegative;            break;
        case RegRawAnisotropyZPositive: res = cfg->rawAnisotropyZPositive;            break;
        case RegRawAnisotropyZNegative: res = cfg->rawAnisotropyZNegative;            break;

        case RegRequestBootloader: startBootloader(); break;
        case RegConfigFlashBegin:  {
            unsigned int real = 0x7C00 + addr - RegConfigFlashBegin;
            res = *reinterpret_cast<unsigned char*>(real);
//            unsigned int word = real & (~3);
//            unsigned int flash = *reinterpret_cast<unsigned int*>(word);
//            unsigned int roll = 4 - (real & 3);
//            unsigned int byte = (flash >> (roll*8u)) & 0xFF;
//            res = byte;
            break;
        }
        case RegConfigFlashEnd:    res = 0;                             break;
        case RegRsBaudrate100:     res = cfg->RsBaudrate/100;           break;
        case RegRsParity:          res = cfg->RsParity;                 break;
        case RegRsStopbits:        res = cfg->RsStopBits;               break;
        case RegRsProtocol:        res = cfg->protocol;                 break;
        case RegRsStartConfig:     res = 0;                             break;
        case RegMagic1:            res = 0;                             break;
        case RegMagic2:            res = 0;                             break;
        case RegWeakMagic:         res = 0;                             break;
        case RegResetCountdown:    res = m_tickEnd ? m_tickEnd - tickVar : 0; break;
        case RegProgAction:        res = 0;                             break;
#if !IS_REDUSE
        case RegAiArgument0:       res = m_ai.args[0]; break;
        case RegAiArgument1:       res = m_ai.args[1]; break;
        case RegAiArgument2:       res = m_ai.args[2]; break;
        case RegAiArgument3:       res = m_ai.args[3]; break;
        case RegAiCmd:             res = m_ai.cmd; break;
        case RegAiIndex:           res = m_ai.index; break;
        case RegAiResultCode:      res = m_ai.resultCode; break;
        case RegAiResultLen:       res = m_ai.resultLen; break;
        case RegAiStatusSequence:  res = m_ai.sequence; break;
        case RegAiDataBegin:       res = m_ai.data[addr - RegAiDataBegin]; break;
        case RegAiDataLast:        isErr = true; break;


//        case RegAiStreamPackNumber:res = m_ai.getCurrentReadPack(); break;
//        case RegAiStreamPackData:
//            res = m_ai.data[addr - RegAiStreamPackData + m_ai.startIndexForCurrentStream()];
//            break;
//        case RegAiStreamPackReady: res = m_ai.readyStreamPackNumber; m_ai.incrementCurrentStreamPackNumber(); break;

        case RegAiStreamAddressArray:break;
        case RegAiStreamPrevNumber:  res = m_ai.currentStreamPackNumber + (m_ai.readyStreamPackNumber == m_ai.currentStreamPackNumber ? 1024 : 0); break;
        case RegAiStreamPackReady:   res = m_ai.readyStreamPackNumber; m_ai.wdtFill(); break;
        case RegAiStreamAddressLast: break;
        case RegAiStreamPackDataLast:
            res = m_ai.data[addr - currentAiNumber + m_ai.startIndexForCurrentStream()];
            break;



#endif

        default: isErr = true; break;
        }
        if(!isErr)
            m_bus->partNextReg(res);
//        if(isErr){
//            u->putch(0xFF);
//            u->hexByte(i);
//            u->putch(0xEE);
//            u->hexByte(subaddr >> 8);
//            u->hexByte(subaddr & 0xFF);
//            u->putch(0xDD);
//            u->hexByte(addr >> 8);
//            u->hexByte(addr & 0xFF);
//            u->putch(0xCC);
//            u->sendBreak();
//        }
    }


    if(isErr){
        m_bus->sendError(func, addr == RegAngleX ? ModBusSimple::ErrInProcess : ModBusSimple::ErrAddressUnavailable);
        DBG(u->sendBreak());
        DBG(u->printf(".E:ADR=%X(%d).",address,count));
    }else{
        m_bus->partSend();
        clearTick();
    }
}

int AngleBus::writeReg(int addr, int value)
{
    int func = 0x06;

    dbgVal |= 1;

    RsRegisters subaddr = static_cast<RsRegisters>(addr);
    if(addr >= RegSilientUniqStart && addr < RegSilientUniqTime){
        if(addr == RegSilientUniqStart)
            m_isSilientUniqEqual = true;
        subaddr = RegSilientUniqStart;
    }
//    bool isAntiMagic = (addr >= RegMyId && addr <= RegSleepUniqFirst4) ||
//                       (addr >= RegAiArgument0 && addr <= RegAiDataLast) ||
//                       (addr >= RegAiStreamPrevNumber && addr <= RegAiStreamPackDataLast);
//    if(!isAntiMagic && !(subaddr == RegRequestBootloader || subaddr == RegWeakMagic || subaddr == RegSensorReset || subaddr == RegResetCountdown || subaddr == RegFastReboot)){
//        if(m_weakMagic != RSConstWeakMagic){
//            m_bus->sendError(func, ModBusSimple::ErrCantFunction);
//            return -2;
//        }else{
////            if(m_isRsChanged && !(subaddr == RegMagic1 || subaddr == RegMagic2 || subaddr == RegProgAction || subaddr == RegResetCountdown)){
////                m_bus->sendError(func, ModBusSimple::ErrFatalAction);
////                return;
////            }
//        }
//    }
    dbgVal |= 2;

    if(!(subaddr==RegMagic1 || subaddr==RegMagic2 || subaddr == RegProgAction || subaddr == RegWeakMagic)){
        m_magic1 = 0;
        m_magic2 = 0;
        dbgVal |= 4;
    }

    if(addr >= RegAiDataBegin && addr <= RegAiDataLast)
        subaddr = RegAiDataBegin;
//    if(addr >= RegAiStreamPackData && addr < RegAiStreamPackReady)
//        subaddr = RegAiStreamPackData;

    if(addr > RegAiStreamPrevNumber && addr <= RegAiStreamPackDataLast){
        subaddr = RegAiStreamPackDataLast;
    }

    MemConfig *cfg = AngleConfig::instance()->currentConfig();

    union {
        int16_t i16;
        uint16_t u16;
    }convert;
    convert.u16 = value;

    int vsign = convert.i16;
    int res = value;
    switch(subaddr){
    case RegId:                 cfg->id = value;  m_setNewAddressAfterAnswer = value;   break;
    case RegSetSilient:         if(m_bus->getId() == value)m_bus->setWeakBroadcast(0); res=m_bus->getWeakBroadcast(); break;
    case RegIdStd:              //fall
    case RegIdAny:              cfg->id = value;                                        break;
    case RegVersion:            //fall
    case RegAngle001X:          //fall
    case RegAngle001Y:          //fall
    case RegAngle001Xy:         //fall
    case RegTemperature:        //fall
    case RegAngleX:             //fall
    case RegAngleY:             //fall
    case RegAngleZ:             //fall
    case RegTick_L:             //fall
    case RegTick_H:             //fall
    case RegRawGX:              //fall
    case RegRawGY:              //fall
    case RegRawGZ:              //fall
    case RegRawT:               //fall
    case RegConstG1:            //fall
    case RegScaleG:             //fall
    case RegStatMinGX:          //fall
    case RegStatMaxGX:          //fall
    case RegStatJitGX:          //fall
    case RegStatMinGY:          //fall
    case RegStatMaxGY:          //fall
    case RegStatJitGY:          //fall
    case RegStatMinGZ:          //fall
    case RegStatMaxGZ:          //fall
    case RegStatJitGZ:          //fall
    case RegStatMinGT:          //fall
    case RegStatMaxGT:          //fall
    case RegStatJitGT:          //fall
    case RegStatCount:          //fall
    case RegAbsoluteAngleX:     //fall
    case RegAbsoluteAngleY:     //fall
    case RegAbsoluteAngleZ:     //fall
    case RegConfigSaveCount:    //fall
    case RegUniqXored:          //fall
    case RegUniqIdBegin:        //fall
    case RegUniqIdEnd:          res = -2;                                           break;


    case RegMyId:               res = 0;                                            break;
    case RegSilientUniqStart:   m_isSilientUniqEqual &= value == Uuid::instance()->getUUID().uraw[addr - RegSilientUniqStart]; break;
    case RegSilientUniqTime:
        if(m_isSilientUniqEqual && vsign > 0)
            m_silientTicks = vsign << 3;
        else if(!m_isSilientUniqEqual && vsign < 0)
            m_silientTicks = (-vsign) << 3;
        if(!m_isSilientUniqEqual && vsign > 0)
            return -10;//не наша айди, сказали помолчать кому-то - вот он и пусть отвечает :)
        break;
    case RegSetIdIfUniq:        if(m_isSilientUniqEqual && value > 0 && value < 255){
            if(cfg->id != (value & 0xFF)){
                cfg->id = value;
                AngleConfig::instance()->saveConfig(RsConstMagic1,RsConstMagic2);   //TODO потенциально можно испортить настройки (но мало вероятно) [по weakmagic наменять cfg и тут записать]
            }
            m_setNewAddressAfterAnswer = value;
        }break;
    case RegSleepUniqXor4:      if(!m_silientTicks)sleep(Uuid::instance()->getXorUUID() >> 4);  break;
    case RegSleepUniqFirst4:    if(!m_silientTicks)sleep(Uuid::instance()->getUUID().uraw[0] >> 4);break;

    case RegAdxlStarts:         res = -2;                                           break;
    case RegHardwareVersion:    res = -2;                                           break;
    case RegFastReboot:         m_isNeedFastReboot = true;                          break;

    case RegCoefTOffset:        cfg->offsetT = vsign;                               break;
    case RegCoefTMul:           cfg->mulT = value;                                  break;
    case RegCoefTDiv:           cfg->divT = value;                                  break;
    case RegOffsetAngle001X:    cfg->offsetAngleX = vsign;                          break;
    case RegOffsetAngle001Y:    cfg->offsetAngleY = vsign;                          break;
    case RegOffsetAngle001Z:    cfg->offsetAngleZ = vsign;                          break;
    case RegSetThisZerro:       setZerro(value);                                    break;
    case RegSetAutoSendMs:      cfg->autoSendMs = value;                            break;
    case RegSensorGLevel:       res = setGLevel(value); m_isRefresh = true;         break;
    case RegSensorFrequency:    res = setFreq(value);   m_isRefresh = true;         break;
    case RegSensorHalfFilter:   cfg->isSensorHalfFilter = value ? 1 : 0;m_isRefresh = true;break;
    case RegFilterExp:          cfg->filterExp = value; adxlSetFilterExp(value); dbgVal |= 16;   break;
    case RegSensorReset:        if(value) adxlReset();                              break;
    case RegSwapXy:             cfg->isSwapXY = value ? 1 : 0;                      break;
    case RegInvertAngleX:       cfg->isInvertX = value ? 1 : 0;                     break;
    case RegInvertAngleY:       cfg->isInvertY = value ? 1 : 0;                     break;
    case RegInvertAngleZ:       cfg->isInvertZ = value ? 1 : 0;                     break;
    case RegMulAngleX:          cfg->mulAngleX = value;                             break;
    case RegMulAngleY:          cfg->mulAngleY = value;                             break;
    case RegAxeAffect:          cfg->axeAffect = value;                             break;
    case RegDivAngleX:          cfg->divAngleX = value;                             break;
    case RegDivAngleY:          cfg->divAngleY = value;                             break;
    case RegAxeSwap:            cfg->axeSwap   = value;                             break;
    case RegRawZerroX:              cfg->rawZerroX = vsign;                         break;
    case RegRawZerroY:              cfg->rawZerroY = vsign;                         break;
    case RegRawZerroZ:              cfg->rawZerroZ = vsign;                         break;
    case RegRawAnisotropyXPositive: cfg->rawAnisotropyXPositive = value;            break;
    case RegRawAnisotropyXNegative: cfg->rawAnisotropyXNegative = value;            break;
    case RegRawAnisotropyYPositive: cfg->rawAnisotropyYPositive = value;            break;
    case RegRawAnisotropyYNegative: cfg->rawAnisotropyYNegative = value;            break;
    case RegRawAnisotropyZPositive: cfg->rawAnisotropyZPositive = value;            break;
    case RegRawAnisotropyZNegative: cfg->rawAnisotropyZNegative = value;            break;

    case RegRequestBootloader:  startBootloader();                                  break;
    case RegConfigFlashBegin:   res = -2;                                           break;
    case RegConfigFlashEnd:     res = -2;                                           break;
    case RegRsBaudrate100:      cfg->RsBaudrate = value * 100;                 m_isRsChanged = true; startCountdown(); break;
    case RegRsParity:           cfg->RsParity = value &0x3;                    m_isRsChanged = true; startCountdown(); break;
    case RegRsStopbits:         cfg->RsStopBits = value &0x3;                  m_isRsChanged = true; startCountdown(); break;
    case RegRsProtocol:         if(value==485||value=='A')cfg->protocol=value; m_isRsChanged = true; startCountdown(); break;
    case RegRsStartConfig:      m_isNewRs = true;          break;
    case RegMagic1:             m_magic1 = value;                                   break;
    case RegMagic2:             m_magic2 = value;                                   break;
    case RegWeakMagic:          m_weakMagic = value;  dbgVal |= 8;   m_is68=false;                           break;
    case RegResetCountdown:     m_tickEnd = value? tickVar + value : 0;             break;
    case RegProgAction:         {
        if(m_tickEnd){
            res = -2;
        }else{
            if(m_magic1 != RsConstMagic1 || m_magic2 != RsConstMagic2){
                res = -2;
            }else{
                if(value == 1){
                    AngleConfig::instance()->saveConfig(m_magic1,m_magic2);
                }else if(value == RsConstSetDefault || value == RsConstSetFactoryDefault){
                    uint32_t baudrate = cfg->RsBaudrate;
                    uint32_t parity = cfg->RsParity;
                    uint32_t stopBits = cfg->RsStopBits;
                    int id = cfg->id;
                    cfg->setDeafult();

                    if(value!= RsConstSetFactoryDefault){
                        cfg->RsBaudrate = baudrate;
                        cfg->RsParity = parity;
                        cfg->RsStopBits = stopBits;
                        cfg->id = id;
                    }else{
                        m_isRsChanged = cfg->RsBaudrate != baudrate || cfg->RsParity != parity || cfg->RsStopBits != stopBits;
                    }
                    startCountdown();
                    m_magic1 = 0;
                    m_magic2 = 0;
                }else{
                    res = -2;
                }
            }
        }
    }break;

#if !IS_REDUSE

    case RegAiArgument0:       m_ai.args[0]    = value; break;
    case RegAiArgument1:       m_ai.args[1]    = value; break;
    case RegAiArgument2:       m_ai.args[2]    = value; break;
    case RegAiArgument3:       m_ai.args[3]    = value; break;
    case RegAiCmd:             m_ai.cmd        = value; m_ai.m_mode = 1; break;
    case RegAiIndex:           m_ai.index      = value; break;
    case RegAiResultCode:      m_ai.resultCode = value; break;
    case RegAiResultLen:       m_ai.resultLen  = value; break;
    case RegAiStatusSequence:  m_ai.sequence   = value; break;
    case RegAiDataBegin:       m_ai.data[addr - RegAiDataBegin] = value; break;
    case RegAiDataLast:        ; break;//never


    case RegAiStreamPrevNumber: m_ai.currentStreamPackNumber = value; break;
    case RegAiStreamPackReady:   break;
    case RegAiStreamAddressLast: break;
    case RegAiStreamPackDataLast:break;
    case RegAiStreamAddressArray:break;

#endif

    default: m_bus->sendError(func, ModBusSimple::ErrAddressUnavailable); return -3;
    }

    if(res>=0){
        //m_bus->sendAknPack(0x6, addr, res);
    }else if(res < -1){
        m_bus->sendError(func, ModBusSimple::ErrFatalAction);
        return -4;
    }
    return res;
}

void AngleBus::startCountdown()
{
    m_tickEnd = tickVar + 30000;
}



int AngleBus::setZerro(int avgMs)
{
    MemConfig *cfg = AngleConfig::instance()->currentConfig();
    if(!avgMs){
        cfg->offsetAngleX = 0;
        cfg->offsetAngleY = 0;
        cfg->offsetAngleZ = 2;
    }else{
        unsigned int prevt = tickVar;
        int cnt = 0;
        XYZ sum = {0,0,0,0};
        for(int i=0;i<avgMs;){
            if(prevt == tickVar)
                continue;
            i++;
            prevt = tickVar;

            MeasHolder h(cfg);

            sum.x += h.corrected()->ax;
            sum.y += h.corrected()->ay;
            sum.z += h.corrected()->az;
            cnt++;
        }
        if(cnt){
            sum.x /= cnt;
            sum.y /= cnt;
            sum.z /= cnt;
        }

        cfg->offsetAngleX = -sum.x;
        cfg->offsetAngleY = -sum.y;
        cfg->offsetAngleZ = -sum.z;
    }
    return avgMs;

}

int AngleBus::setGLevel(int value)
{
    if(value == 2 || value == 4 || value == 8){
        AngleConfig::instance()->currentConfig()->scaleForG = value;
        return value;
    }else{
        return -2;
    }
}

int AngleBus::setFreq(int value)
{
    // ISM330DLC ODR; legacy ADXL (25/50/100/200/400) тоже принимаются
    if(value == 12 || value == 26 || value == 52 || value == 104 || value == 208 || value == 416 ||
       value == 25 || value == 50 || value == 100 || value == 200 || value == 400){
        AngleConfig::instance()->currentConfig()->sensorFrequency = value;
        return value;
    }else{
        return -2;
    }
}

void AngleBus::startNewRs()
{
    MemConfig *cfg = AngleConfig::instance()->currentConfig();
    bool isBad = false;
    if(cfg->RsStopBits > 3 || cfg->RsStopBits < 1)
        isBad = true;
    if(cfg->RsParity > 2)
        isBad = true;
    int b = cfg->RsBaudrate;
    if(b != 9600 && b != 19200 && b != 57600 && b != 115200)
        isBad = true;

//    if(b%100)
//        isBad = true;
//    b/=100;
//    static const uint16_t dd[]={6,12,24,48,96,144,192,288,384,560,576,1152,1280,2560};
//    bool isFind = false;
//    for(unsigned int i = 0; i<sizeof(dd)/sizeof(*dd);i++){
//        if(dd[i] == b)
//            isFind = true;
//    }
//    isBad |= !isFind;

    if(isBad){
        cfg->RsStopBits = 1;
        cfg->RsParity = 0;
        cfg->RsBaudrate = 115200;
    }

    u->setupNewBaud(cfg->RsBaudrate,cfg->RsStopBits,cfg->RsParity);

}
