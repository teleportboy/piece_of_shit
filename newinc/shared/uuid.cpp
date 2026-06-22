#include "uuid.h"
#include "chip.h"
#include "uart/uart.h"

#define START_FIRM_SECTOR 8
#define LAST_SECTOR 31
#define SECTOR_SIZE 1024
#define ADDR2SECT(a)  ((a) >> 10)

static_assert(SECTOR_SIZE == 1024,"need change ' >> 10 ' ");

const Uuid::UUID &Uuid::getUUID()const
{
    return m_uuid;
}

unsigned char Uuid::getXorUUID() const
{
    return m_xorUuid;
}

uint32_t Uuid::getFirstConfigInt()const
{
    uint32_t z = *reinterpret_cast<uint32_t*>(LAST_SECTOR*SECTOR_SIZE);
    return z;
}

Uuid *Uuid::instance()
{
    static Uuid me;
    return &me;
}

Uuid::Uuid()
{
    fillRealUUID();
    fillRealXorUUID();
}

void Uuid::fillRealUUID()
{
    if(Chip_IAP_ReadUID(m_uuid.words)){
        m_uuid.words[0] = 0;
        m_uuid.words[1] = 0;
        m_uuid.words[2] = 0;
        m_uuid.words[3] = 0;
    }
}

void Uuid::fillRealXorUUID()
{
    m_xorUuid = 0;
    for(unsigned int i=0;i<sizeof(m_uuid.uraw)/sizeof(m_uuid.uraw[0]);i++){
        m_xorUuid ^= m_uuid.uraw[i];
    }

}
