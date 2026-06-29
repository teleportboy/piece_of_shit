#ifndef FLASHER_H
#define FLASHER_H


#include <stdint.h>

class Flasher
{
public:
    union UUID{
        uint32_t words[4];
        char raw[sizeof(words)];
        unsigned char uraw[sizeof(words)];
    };

    Flasher();

    int eraseMem(int fromByte, int sizeInBytes);
    int writeToFlash(int addr, uint32_t *from, int sizeInBytes);

    UUID getUUID();
    char getXorUUID();

    uint32_t getFirstConfigInt();

    bool getIsCanBoot() const;
    void setIsCanBoot(bool isCanBoot);

private:
    int eraseSectors(int from, int cnt);
    bool m_isCanBoot = false;
};

#endif // FLASHER_H
