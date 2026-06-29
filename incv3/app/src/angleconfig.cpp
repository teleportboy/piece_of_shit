#include "angleconfig.h"
#include "chip.h"
#include <string.h>
#include "modbusangleconsts.h"

#define LAST_SECTOR 31
#define SECTOR_SIZE 1024


AngleConfig *AngleConfig::instance()
{
    static AngleConfig me;
    return &me;
}

MemConfig *AngleConfig::currentConfig()
{
    return &m_current;
}

const MemConfig *AngleConfig::flashConfig()
{
    return reinterpret_cast<MemConfig*>(LAST_SECTOR*SECTOR_SIZE);
}

void AngleConfig::saveConfig(int magic1, int magic2)
{
    if(magic1 != RsConstMagic1  || magic2 != RsConstMagic2)
        return;


    static union FullSector{
        MemConfig cfg;
        char raw[SECTOR_SIZE];
        uint32_t u32[sizeof(raw)/sizeof(uint32_t)];
    }full;

    memset(full.raw,0xff,sizeof(full.raw));
    full.cfg = m_current;

    full.cfg.saveSequence = flashConfig()->saveSequence + 1;

    __disable_irq();
    for(int i=0;i<3;i++){
        int ret = Chip_IAP_PreSectorForReadWrite(LAST_SECTOR, LAST_SECTOR);

        if(ret != IAP_CMD_SUCCESS) {
            continue;
        }

        ret = Chip_IAP_EraseSector(LAST_SECTOR, LAST_SECTOR);
        if (ret != IAP_CMD_SUCCESS) {
            continue;
        }

        ret = Chip_IAP_PreSectorForReadWrite(LAST_SECTOR,LAST_SECTOR);
        if (ret != IAP_CMD_SUCCESS) {
            continue;
        }

        /* Write to the last sector */
        ret = Chip_IAP_CopyRamToFlash(LAST_SECTOR*SECTOR_SIZE, full.u32, SECTOR_SIZE);
        if (ret != IAP_CMD_SUCCESS) {
            continue;
        }

        ret = Chip_IAP_Compare(LAST_SECTOR*SECTOR_SIZE, reinterpret_cast<uint32_t>(full.u32), sizeof(SECTOR_SIZE));
        if (ret != IAP_CMD_SUCCESS) {
            continue;
        }
    }
    __enable_irq();

}

AngleConfig::AngleConfig()
{
    memcpy(&m_current, flashConfig(), sizeof(m_current));
    if((m_current.saveSequence == 0xFFFFFFFF) || ((m_current.isSwapXY & 0xF) == 0xF)){
        unsigned int id = m_current.id;
        m_current.setDeafult();
        m_current.id = id;
    }
    m_current.correct(false);
}

// нейтральный коэффициент анизотропии = 2^14
#define ANISOTROPY_NEUTRAL 16384

void MemConfig::setDeafult()
{
    memset(this,0,sizeof(*this));
    id = 0xFFFFFFFF;
    version = RsConstAngleVersion;
    protocol = 485;
    RsBaudrate = 115200;
    RsStopBits = 1;

    filterExp = 12;
    scaleForG = 2;
    sensorFrequency = 104;  // ближайший валидный ODR ISM330DLC (CTRL1_XL ODR=0x4)

    // ISM330: OUT_TEMP -> °C через (raw*mulT/divT)+offsetT
    mulT = 1;
    divT = 256;
    offsetT = 25;

    // axeAffect/axeSwap==0: стандартный маппинг осей; mulAngle*/divAngle*==0: без преобразования
    correct(true);
}

void MemConfig::correct(bool force)
{
    //const short vv = -1;
    if(force || (rawZerroX == -1 && rawZerroY == -1 && rawZerroZ == -1)){
        rawZerroX = 0;
        rawZerroY = 0;
        rawZerroZ = 0;
    }

    // невалидный коэффициент анизотропии: бит 0x8000 или ноль
    if(force ||

        ((rawAnisotropyXPositive | rawAnisotropyXNegative |
          rawAnisotropyYPositive | rawAnisotropyYNegative |
          rawAnisotropyZPositive | rawAnisotropyZNegative) & 0x8000) ||

        rawAnisotropyXPositive == 0 || rawAnisotropyXNegative == 0 ||
        rawAnisotropyYPositive == 0 || rawAnisotropyYNegative == 0 ||
        rawAnisotropyZPositive == 0 || rawAnisotropyZNegative == 0 ) {

        rawAnisotropyXPositive = ANISOTROPY_NEUTRAL;
        rawAnisotropyXNegative = ANISOTROPY_NEUTRAL;
        rawAnisotropyYPositive = ANISOTROPY_NEUTRAL;
        rawAnisotropyYNegative = ANISOTROPY_NEUTRAL;
        rawAnisotropyZPositive = ANISOTROPY_NEUTRAL;
        rawAnisotropyZNegative = ANISOTROPY_NEUTRAL;
    }

    //isSensorHalfFilter = 1;
    //scaleForG = 2;
}

bool MemConfig::isValid() const
{
    // Версия должна совпадать с текущей или одной из совместимых старых.
    if(version != RsConstAngleVersion &&
       version != RsConstAngleVersionOld  && version != RsConstAngleVersionOld2 &&
       version != RsConstAngleVersionOld3 && version != RsConstAngleVersionOld4)
        return false;

    const uint32_t a[6] = {
        rawAnisotropyXPositive, rawAnisotropyXNegative,
        rawAnisotropyYPositive, rawAnisotropyYNegative,
        rawAnisotropyZPositive, rawAnisotropyZNegative
    };
    for(int i=0;i<6;i++){
        if(a[i] == 0 || a[i] == 0xFFFF || (a[i] & 0x8000))
            return false;
    }
    return true;
}

bool AngleConfig::ensureValid()
{
    if(m_current.isValid())
        return false;

    unsigned int id = m_current.id;
    m_current.setDeafult();
    m_current.id = id;
    saveConfig(RsConstMagic1, RsConstMagic2);

    // перечитать из флеша; страховка на случай сбоя записи
    memcpy(&m_current, flashConfig(), sizeof(m_current));
    m_current.correct(false);
    return true;
}
