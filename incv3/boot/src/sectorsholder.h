#ifndef SECTORSHOLDER_H
#define SECTORSHOLDER_H

#include <stdint.h>

union Sector
{
    char raw[1024];
    unsigned char uraw[sizeof(raw)];
    uint32_t u32raw[sizeof(raw)/sizeof(uint32_t)];
    long long llraw[sizeof(raw)/sizeof(long long)];
    void clear();
};


class SectorsHolder
{
public:
    static SectorsHolder *instance();


    uint32_t *uwrite();
    uint32_t *ufirst();
    char *first();
    char *write();

    void clearWrite();

private:
    SectorsHolder();
    Sector m_first;
    Sector m_write;
};

#endif // SECTORSHOLDER_H
