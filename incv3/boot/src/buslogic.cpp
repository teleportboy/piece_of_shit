#include "buslogic.h"
#include "flasher.h"
#include "sectorsholder.h"
#include "modbusconstant.h"
#include "uart/uart.h"
#include "wdttool.h"

#define DEBUG 0

#if DEBUG
#define DEBUG_MUL 10000
#define DBG(a) a
#else
#define DEBUG_MUL 1
#define DBG(a)
#endif
#define WAIT_NOTHING    (3 * 1000 * (DEBUG_MUL))
#define WAIT_SMALL      (6 * 1000 * (DEBUG_MUL))
#define WAIT_BIG        (15* 1000 * (DEBUG_MUL))

#define GET16(arr) ((static_cast<unsigned int>(static_cast<unsigned char>((arr)[0]))<<8) | static_cast<unsigned char>((arr)[1]) )
#define GET8(arr) (static_cast<unsigned int>(static_cast<unsigned char>((arr)[0])))

extern volatile unsigned int tickVar;

extern "C" void __top_Flash();
static const int startFirmWare = reinterpret_cast<uintptr_t>(&__top_Flash);

void sleep(int ms);
void wdtFeed();


volatile unsigned int wdtPeriodXaxa = 20;
//static_assert(startFirmWare == 0x2400,"wrong start");


BusLogic::BusLogic(ModBusSimple *bus):
    m_bus(bus)
{

}
#include "chip.h"
void BusLogic::doWork()
{
    clearTick();
    m_currentWaitMs = WAIT_NOTHING;

    //unsigned char c[]={0xf3,0x04,0,4,0,1,0x65,0x19};
    //m_bus->insertNewPack(c,sizeof(c));

//    if(startFirmWare != 0x2400){
//        u->puts("ERROR.");
//    }else{
//        for(int i = 0;i <32;i++){
//            u->hexByte(*reinterpret_cast<unsigned char*>(startFirmWare + i));
//            u->puts(" ");
//        }
//        u->puts("\r\n");
//    }

//    unsigned int prevTick = tick();
    while(tick() < m_currentWaitMs){
        processCmds();
//        if(prevTick + 200 < tick()){
//            prevTick = tick();
//            u->putch('.');
//        }
        wdtFeed();
    }

}

unsigned int BusLogic::tick() const
{
    return tickVar - m_startTick;
}

int reqAngleCount = 0;
void BusLogic::processCmds()
{
    int len = m_bus->getPackLen();
    //LPC_GPIO_PORT->SET[0] = (1 << 0);

    if(!len)
        return;
    const char *pack = m_bus->extractPack();

    int id = pack[0];
    int func = pack[1];
    int addr = GET16(pack+2);

    if(addr == MB_RegAngle001X && ++reqAngleCount > 4){
        m_currentWaitMs = 0;
        return;
    }

    if(id == MB_BROADKAST_WEAK && addr == MBADDR_CURRENTID_STD)
        return;

    wdtFeed();

    //u->printfn("[recv: %d %d %X]",id,func, addr);

    //ChangeId ans(m_bus,id);
    m_bus->setAnswerId(id);


    switch(func){
    case 0x03: //fall
    case 0x04: readReg(func,addr,GET16(pack+4));  break;
    case 0x06: writeReg(addr,GET16(pack+4));    break;
    case 0x10:
        if(GET16(pack+4) << 1u == (GET8(pack + 6) )){
            writeData(addr, pack+7, GET8(pack + 6));
        }else{
            DBG(u->printfn(".strangeData:A=%X,C=%d,n=%d.",addr,GET16(pack+4),GET8(pack + 6)));
        }
        break;
    default: m_bus->sendError(0x6, 1); break;
    }




    m_bus->clearRxAfterTx();
}


void BusLogic::clearTick()
{
    m_startTick = tickVar;
}



#define PRGSTATUS_MASK_ERROR    (1<<7)
#define PRGSTATUS_MASK_MAGIC    (1<<0)
#define PRGSTATUS_MASK_ERASE    (1<<1)
#define PRGSTATUS_MASK_LOAD1    (1<<2)
#define PRGSTATUS_MASK_WRITE2   (1<<3)
#define PRGSTATUS_MASK_WRITEL   (1<<4)
#define PRGSTATUS_MASK_WRITE1   (1<<5)
#define PRGSTATUS_MASK_LOADED   (1<<6)

/*
 * 0x00        - ID
 * 0x04...0x13 - UNIQ_ID bytes
 * 0x20        - flashId
 * 0x2A        - status
 * 0x2B        - programm Status.  bit 0 - magic, 1 - erase, 2 - load 1 sector, 3 - write second sector, 4 - write last sector, 5 - write first sector, 6 - all loaded, 7 - error fixed
 * 0x30        - writeMagic1 0x4B65
 * 0x31        - writeMagic1 0x726E
 * 0x32        - if magicok = 2 else = 1
 * 0x33..0x3F  - reserved
 *
 *
 * 0x100       - size of firmware
 * 0x102       - current flash address
 *
 *
 * 0x2000.. - flash write (must write from (0x2000 + [102]) by 1-250 bytes
 *
 */

/*
 * адреса
 * 0   - full broadcast - всегда работает (не маскируемый)
 * 243 - только наши датчики на него отвечают, но все
 *
 * регистры
 * 0x1000... 0x10FF - для ID определения
 *
 * 0x1000 - всегда читается как текущий ID - можно вписать (бродкаст 243 работает всегда)
 * 0x1001 - если сюда записть ID - то датчик перестанет реагирвать на бродкаст от 243
 * 0x1002 - всегда читается как текущий ID - можно вписать (бродкаст 243 не работает никогда)
 * 0x1003 - всегда читается как текущий ID - ответ происходит через sleep(ID). маскируется по 0x1001
 * 0x1004 - стандартная магия определния датчика угла наклона = 0xb46d . маскируется по 0x1001
 * 0x1005 - доступ к этой ячейке отключает таймаут загрузчика
 *
 * 0x1100..0x1500 - 1kb - чтение конфиг-флешки по адресам 7C00..8000
 *
 * 0x1800..0x1810 - UNIQ_ID bytes
 * 0x1820         - FLASH-ID
 *
 * 0x1A00         - статус последней операции работы с флешем (код возврата)
 * 0x1A01         - programm Status.  bit 0 - magic, 1 - erase, 2 - load 1 sector, 3 - write second sector, 4 - write last sector, 5 - write first sector, 6 - all loaded, 7 - error fixed
 *
 * 0x1A30         - writeMagic1 0x4B65
 * 0x1A31         - writeMagic1 0x726E  после выставления магии - все FLASH/PRG переменные зануляются.
 * 0x1A32         - if magicok = 3 else !=3  (битовая маска от magic)  - запись сюда сбрасывает магию
 *
 *
 * эти регистры работают только когда магия в апогее
 * 0x1F00         - size of firmware - при записи - если prgStatus & erase == 0 - происходит erase, prgStatus |= erase
 * 0x1F02         - current flash address
 *
 *
 * 0x2000.. - flash write (must write from (0x2000 + [102]) by 1-250 bytes (CMD 0x10)
 *
 *
 *
 *
 *
 */

class UUIDholder{
public:
    static UUIDholder *instance(){static UUIDholder me; return &me;}
    unsigned char *uuidBytes(){
        return m_uuid.uraw;
    }
private:
    UUIDholder(){
        m_uuid = Flasher().getUUID();
    }
    Flasher::UUID m_uuid;
};

void startApp();

void BusLogic::readReg(int func, int address, int count)
{
    bool isErr = false;
    m_bus->partStart(func);
    int addr = address;
    for(int i=0;i<count;i++,addr++){
        unsigned int subaddr = addr;
        if(addr >=MBADDR_CONFIG_FLASH && addr < MBADDR_CONFIG_FLASH+1024)
            subaddr = MBADDR_CONFIG_FLASH;
        if(addr >= MBADDR_PROC_UNIQ_ID && addr <= MBADDR_PROC_UNIQ_ID+16)
            subaddr = MBADDR_PROC_UNIQ_ID;

        int res = -1;
        switch(subaddr){
//        case 5: {if(!isMagicOk())m_currentWaitMs = 0;} break;
//        case MBADDR_CURRENTID_SLEEP : sleep(m_bus->getId()<<1); res = m_bus->getId(); m_currentWaitMs = WAIT_BIG; break;
        case MBADDR_SETSILIENT      : res = m_bus->getWeakBroadcast() ? 1 : 0; break;
        case MBADDR_CURRENTID_STD   : sleep(m_bus->getId()>>1); res = m_bus->getId(); break;
        case MBADDR_CURRENTID_ANY   : sleep(m_bus->getId()>>1); res = m_bus->getId(); break;
        case MBADDR_ANGE_VERSION - 0x1000://fall
        case MBADDR_ANGE_VERSION    : res = MB_VERISON_MAGIC;m_currentWaitMs = WAIT_BIG; break;
        case MBADDR_BOOTLOADER_ON   : res = m_currentWaitMs > WAIT_SMALL; break;
        case MBADDR_TICKVARH        : res = tickVar>>16; break;
        case MBADDR_TICKVARL        : res = tickVar&0xFFFF; break;
        case MBADDR_CONFIG_FLASH    : {
            unsigned int real = 0x7C00 + addr - MBADDR_CONFIG_FLASH;
            unsigned int word = real & (~3);
            unsigned int flash = *reinterpret_cast<unsigned int*>(word);
            unsigned int roll = 4 - (real & 3);
            unsigned int byte = (flash >> (roll*8u)) & 0xFF;
            res = byte; break;
        }
        case MBADDR_PROC_UNIQ_ID_XOR: res = Flasher().getXorUUID(); break;
        case MBADDR_PROC_UNIQ_ID    : res = UUIDholder::instance()->uuidBytes()[addr - MBADDR_PROC_UNIQ_ID]; break;
        case MBADDR_FLASH_ID        : res = (*reinterpret_cast<unsigned int*>(0x7C00))&0xFFFF; break;
        case MBADDR_STATUS_FLASHOPER: res = m_status; break;
        case MBADDR_PROGRAMM_STATUS : res = m_prgStatus; break;
        case MBADDR_MAGIC1          : res = m_isMagicOk1; break;
        case MBADDR_MAGIC2          : res = m_isMagicOk2; break;
        case MBADDR_IS_MAGIC        : res = isMagicOk() ? MB_OK_MAGIC : m_isMagicOk1*1 + m_isMagicOk2*2 ; break;
        case MBADDR_SET_SIZE        : res = m_fullSize; break;
        case MBADDR_CURRENT_ADDRESS : res = m_currentPos; break;
        case MBADDR_START_APP       : res = 0; break;
        default: isErr = true; break;
        }
        if(res>=0){
            m_bus->partNextReg(res);
        }
    }

    if(isErr){
        m_bus->sendError(func, ModBusSimple::ErrAddressUnavailable);
        DBG(u->sendBreak());
        DBG(u->printf(".E:ADR=%X(%d).",address,count));
    }else{
        m_bus->partSend();
        clearTick();
    }
}

void BusLogic::prepareProgramm()
{
    m_currentPos = 0;
    m_posInSecor = 0;
    m_writeAddress = startFirmWare + sizeof(Sector);
    m_prgStatus = 0;
    m_status = 0;
}

bool BusLogic::setSize(unsigned int size)
{
    if(size < 512 || size > (30-8)*1024)
        return false;
    if(!(m_prgStatus & MB_PRGSTAT_ERASE) || m_fullSize != size){
        m_fullSize = size;
        m_status = Flasher().eraseMem(startFirmWare, m_fullSize);
        prepareProgramm();
        m_prgStatus = 0;
        m_prgStatus |= m_status ? PRGSTATUS_MASK_ERROR : PRGSTATUS_MASK_ERASE;
        return m_status ? false: true;
    }

    return m_fullSize == size;
}

bool BusLogic::checkFirmware(const char *sector)
{
    sector += 48*4;
    return sector[0]=='K' && sector[1]=='e' && sector[2]=='r' && sector[3]=='n' ;
}

void BusLogic::writeReg(int addr, int value)
{
    int func = 0x06;
    if(!isMagicOk() && addr >= MBADDR_SET_SIZE){
        m_bus->sendError(func, ModBusSimple::ErrCantFunction);
        return;
    }

    bool isWasMagic = isMagicOk();

//    if(addr < 0x1000)
//        addr += 0x1000;

    int valAnswer = value;
    switch(addr){
    case MBADDR_CURRENTID_STD   : //fall
    case MBADDR_CURRENTID_ANY   : //fall
    case MBADDR_CURRENTID_SLEEP : m_bus->setId(value); valAnswer = m_bus->getId(); break;
    case MBADDR_SETSILIENT      : if(m_bus->getId() == value)m_bus->setWeakBroadcast(0); valAnswer=m_bus->getWeakBroadcast(); break;
    case MBADDR_ANGE_VERSION    : break;
    case MBADDR_BOOTLOADER_ON   : m_currentWaitMs = value ? WAIT_BIG : m_currentWaitMs; break;
    case MBADDR_CONFIG_FLASH    : valAnswer =- 2; break;
    case MBADDR_PROC_UNIQ_ID_XOR: valAnswer =- 2; break;
    case MBADDR_PROC_UNIQ_ID    : valAnswer =- 2; break;
    case MBADDR_FLASH_ID        : valAnswer =- 2; break;
    case MBADDR_STATUS_FLASHOPER: m_status = value; break;
    case MBADDR_PROGRAMM_STATUS : m_prgStatus = value; break;
    case MBADDR_MAGIC1          : m_isMagicOk1 = value == MB_PRG_MAGIC1; wdtPeriodXaxa = 50; break;
    case MBADDR_MAGIC2          : m_isMagicOk2 = value == MB_PRG_MAGIC2; break;
    case MBADDR_IS_MAGIC        : m_isMagicOk1 = m_isMagicOk2 = 0; break;
    case MBADDR_SET_SIZE        : m_fullSize = 1; break;//if(!setSize(value)) valAnswer = -2; else valAnswer = m_fullSize; break;
    case MBADDR_CURRENT_ADDRESS : valAnswer =- 2; break;
    case MBADDR_START_APP       : break;
    default: m_bus->sendError(func, ModBusSimple::ErrAddressUnavailable); return;
    }

    if(!isWasMagic && isMagicOk()){
        prepareProgramm();
    }

    if(valAnswer>=0){
        m_bus->sendAknPack(0x6, addr, valAnswer);
        clearTick();
    }else if(valAnswer < -1){
        m_bus->sendError(func, ModBusSimple::ErrFatalAction);
    }

    if(addr == MBADDR_SET_SIZE){
        m_fullSize = 0;
        if(!setSize(value)){
            DBG(u->printfn(".erase-error:%d",value));
            m_fullSize = m_status;
        }
    }
    if(addr == MBADDR_START_APP && value){
        //sleep(100);
        //startApp();
        m_currentWaitMs = 0;
    }

}

void BusLogic::writeData(int addr, const char *data, int len)
{
    if(addr < MBADDR_DATA){
        m_bus->sendError(0x10, 2);
        return;
    }
    addr -= MBADDR_DATA;

    if(static_cast<unsigned int>(addr)!=m_currentPos){
        m_bus->sendAknPack(0x10, addr, len); //подтверждение но сами нагло забиваем
        return;
    }

    for(int i=0;i<len;i++){
        if(!(m_prgStatus & PRGSTATUS_MASK_ERROR)){
            loadOneSymvol(*data++);
        }
    }
    m_bus->sendAknPack(0x10, addr, len);
}

bool BusLogic::isMagicOk() const
{
    return m_isMagicOk1 && m_isMagicOk2;
}

void BusLogic::loadOneSymvol(char c)
{
    if(m_currentPos >= m_fullSize)
        return;

    SectorsHolder *h = SectorsHolder::instance();
    const int secSize = sizeof(Sector);

    if(m_currentPos < secSize){
        h->first()[m_currentPos] = c;
    }else {
        if(m_currentPos == secSize){
            m_prgStatus |= PRGSTATUS_MASK_LOAD1;
            DBG(u->puts(".LOAD1."));
            if(!checkFirmware(h->first())){
                m_prgStatus |= PRGSTATUS_MASK_ERROR;
                m_status = 99;
                return;
            }
        }
        h->write()[m_posInSecor++] = c;
        if(m_posInSecor >= secSize){
            int err = Flasher().writeToFlash(m_writeAddress,h->uwrite(),m_posInSecor);
            if(err){
                m_prgStatus |= PRGSTATUS_MASK_ERROR;
                m_status = err;
                return;
            }
            m_prgStatus |= PRGSTATUS_MASK_WRITE2;
            DBG(u->puts(".WRITEx."));

            h->clearWrite();
            m_writeAddress += m_posInSecor;
            m_posInSecor = 0;
        }
    }
    m_currentPos++;

    if(m_currentPos == m_fullSize){
        m_prgStatus |= PRGSTATUS_MASK_LOADED;
        DBG(u->puts(".LOADED."));
        if(m_posInSecor){
            if(m_posInSecor<65)
                m_posInSecor = 64;
            else if(m_posInSecor < 128)
                m_posInSecor = 128;
            else if(m_posInSecor < 256)
                m_posInSecor = 256;
            else
                m_posInSecor = 1024;

            int err = Flasher().writeToFlash(m_writeAddress,h->uwrite(),m_posInSecor);
            if(err){
                m_prgStatus |= PRGSTATUS_MASK_ERROR;
                m_status = err;
                m_currentPos = 0;
            }else{
                m_prgStatus |= PRGSTATUS_MASK_WRITEL;
                DBG(u->puts(".WRITEL."));
            }
        }

        if(m_currentPos){
            int err = Flasher().writeToFlash(startFirmWare,h->ufirst(), secSize);
            if(err){
                m_prgStatus |= PRGSTATUS_MASK_ERROR;
                m_status = err;
                m_currentPos = 0;
            }else{
                m_prgStatus |= PRGSTATUS_MASK_WRITE1;
                DBG(u->puts(".WRITE1."));
            }
        }
    }

}
