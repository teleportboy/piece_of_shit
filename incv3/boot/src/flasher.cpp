#include "flasher.h"
#include "chip.h"
#include "uart/uart.h"

#define START_FIRM_SECTOR 9
#define LAST_SECTOR 31
#define SECTOR_SIZE 1024
#define ADDR2SECT(a)  ((a) >> 10)

static_assert(SECTOR_SIZE == 1024,"need change ' >> 10 ' ");

Flasher::Flasher()
{

}

int Flasher::eraseMem(int fromByte, int sizeInBytes)
{
    return eraseSectors(ADDR2SECT(fromByte), ADDR2SECT(sizeInBytes+(SECTOR_SIZE-1))-1);
}

int Flasher::writeToFlash(int addr, uint32_t *from, int sizeInBytes)
{
    if(addr & 0x3F){
        return -2;
    }
    if(addr < START_FIRM_SECTOR*SECTOR_SIZE && !m_isCanBoot)
        return 68;
    if(addr + sizeInBytes >= LAST_SECTOR*SECTOR_SIZE)
        return -3;
    int sect = ADDR2SECT(addr);

    if(sect != ADDR2SECT(addr+sizeInBytes-1))
        return 67;

    int ret = Chip_IAP_PreSectorForReadWrite(sect, sect);
    if (ret != IAP_CMD_SUCCESS) {
        return ret;
    }

    /* Write to the last sector */
    ret = Chip_IAP_CopyRamToFlash(addr, from, sizeInBytes);
    if (ret != IAP_CMD_SUCCESS) {
        return ret;
    }

    ret = Chip_IAP_Compare(addr, reinterpret_cast<uint32_t>(from), sizeInBytes);
    if (ret != IAP_CMD_SUCCESS) {
        return ret;
    }
    return 0;
}

Flasher::UUID Flasher::getUUID()
{
    UUID uid;
    if(Chip_IAP_ReadUID(uid.words)){
        uid.words[0] = 0;
        uid.words[1] = 0;
        uid.words[2] = 0;
        uid.words[3] = 0;
    }
    return uid;
}

char Flasher::getXorUUID()
{
    UUID uid = getUUID();
    char c = 0;
    for(unsigned int i=0;i<sizeof(uid.raw);i++){
        c ^= uid.raw[i];
    }
    return c;
}

uint32_t Flasher::getFirstConfigInt()
{
    uint32_t z = *reinterpret_cast<uint32_t*>(LAST_SECTOR*SECTOR_SIZE);
    return z;
}

int Flasher::eraseSectors(int from, int cnt)
{
    if(from < START_FIRM_SECTOR || cnt<1 || from+cnt >= LAST_SECTOR){
        if(!m_isCanBoot)
            return -1;
    }

    //u->printf("er: %d-%d.",from, from+cnt);

    int ret = Chip_IAP_PreSectorForReadWrite(from, from+cnt);

    if(ret != IAP_CMD_SUCCESS) {
        return ret;
    }

    ret = Chip_IAP_EraseSector(from, from+cnt);
    if (ret != IAP_CMD_SUCCESS) {
        return ret;
    }

    return 0;
}

bool Flasher::getIsCanBoot() const
{
    return m_isCanBoot;
}

void Flasher::setIsCanBoot(bool isCanBoot)
{
    m_isCanBoot = isCanBoot;
}
