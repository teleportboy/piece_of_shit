#include "sectorsholder.h"
#include <string.h>

SectorsHolder *SectorsHolder::instance()
{
    static SectorsHolder me;
    return &me;
}

uint32_t *SectorsHolder::uwrite()
{
    return m_write.u32raw;
}

uint32_t *SectorsHolder::ufirst()
{
    return m_first.u32raw;
}

SectorsHolder::SectorsHolder()
{
    m_first.clear();
    m_write.clear();
}


char *SectorsHolder::write()
{
    return m_write.raw;
}

void SectorsHolder::clearWrite()
{
    m_write.clear();
}

char *SectorsHolder::first()
{
    return m_first.raw;
}

void Sector::clear()
{
    memset(llraw,0xFF,sizeof(llraw));
}
