#ifndef UUID_H
#define UUID_H


#include <stdint.h>

class Uuid
{
public:
    union UUID{
        uint32_t words[4];
        //char raw[sizeof(words)];
        unsigned char uraw[sizeof(words)];
    };

    const UUID &getUUID()const;
    unsigned char getXorUUID()const;
    uint32_t getFirstConfigInt()const;

    static Uuid *instance();
private:
    Uuid();
    void fillRealUUID();
    void fillRealXorUUID();

private:
    UUID m_uuid;
    unsigned char m_xorUuid;
};

#endif // FLASHER_H
