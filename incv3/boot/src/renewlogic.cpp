#include "renewlogic.h"
#include "uart/uart.h"
#include "sectorsholder.h"
#include "flasher.h"
#include <string.h>
#include <stdlib.h>
#include "StrIntFloat.h"

#define RAMFUNC __attribute__ ((long_call, section (".ramfunctions")))

extern "C" void __top_Flash();

static const int waitFirstTime = 10000;
static const int bigTimeout = 60000;
static const int startFirmWare = reinterpret_cast<uintptr_t>(&__top_Flash);


void sleep(int ms);

RenewLogic::RenewLogic(volatile unsigned int &tick):
    m_tick(tick)
{

}

void RenewLogic::doWork()
{
    clearTick();
    bool isNeed = !isFlashWithFirm();
    if(!isNeed){
        int cntTotal = 0;
        int cntVopros = 0;
        while(tick() < waitFirstTime && !isNeed){
            if(u->kbhit()){
                cntTotal++;
                char k = u->getch();
                if(k == '?')
                    cntVopros++;
                else
                    cntVopros=0;
                if(cntVopros > 4)
                    isNeed = true;
                if(cntTotal - cntVopros > 4)
                    break;
            }
        }
    }

    if(!isNeed){
        u->printfn("Debug exit");
        return;
    }
    u->puts("ready\r\n");


    loadFirm();
    u->puts("\r\nend");

    if(!isFlashWithFirm()){
        u->puts("\r\nERROR - firmware not loaded\r\n");
    }

}

unsigned int RenewLogic::tick() const
{
    return m_tick - m_startTick;
}

bool RenewLogic::isFlashWithFirm() const
{
    return false;
}
extern void startApp();

void RenewLogic::doCmdSize(const char *sizeLine)
{
    int size = m_atol(sizeLine+5);

    u->printfn("size = %d",size);

    if(size < 64 || size > 23*1024){
        u->printfn("wrong size");
        //return;
    }

    //sleep(1000);
    u->printfn("Erasing......");
    int t = tick();
    int ret = Flasher().eraseMem(startFirmWare, size);
    t = tick() - t;
    u->printfn("Erase[%X] time = %d ms, ret = %d, (%d,%d)",startFirmWare,t,ret,startFirmWare>>10, (size+1023)>>10);

    sleep(1000);

    if(!ret){
        m_fullSize = size;
        bool isOk = loadBinary();

        u->printfn("loaded %b",isOk);

        sleep(2000);

        char buf[10];
        int pos = 0;
        for(;pos<8 && u->kbhit();pos++){
            buf[pos++] = u->getch();
        }
        buf[pos] = 0;

        u->printfn("exit. Rest = %d. [%s]",strlen(buf),buf);
        sleep(300);
        //startApp();
    }
}

void RenewLogic::doCmdGo(const char *sizeLine)
{
    sizeLine++;
    u->printfn("start...");
    sleep(300);
    startApp();
    u->printfn("ERROR");
    sleep(1000);
}

void RenewLogic::loadFirm()
{
    SectorsHolder::instance();

    const char *sizeLine = rcvCmd(true);
    if(!sizeLine || !*sizeLine){
        u->puts("no input.\r\n");
        return;
    }

    if(strlen(sizeLine) < 6){
        u->puts("malo");
        return;
    }

    if(!memcmp(sizeLine,"size ",5)){
        doCmdSize(sizeLine);
    }else if(!memcmp(sizeLine,"go",2)){
        doCmdGo(sizeLine);
    }

}

bool RenewLogic::loadBinary()
{
    int pos = 0;
    const int secSize = sizeof(Sector);
    //const int pageSize = 64;
    int curr = 0;
    int writeAddr = startFirmWare + secSize;
    SectorsHolder *h = SectorsHolder::instance();
    Flasher flash;
    clearTick();
    int max = 0;
    while(pos < m_fullSize && tick()<bigTimeout){
        if(u->kbhit()){
            if(u->readyCount() > max){
                max = u->readyCount();
            }
            char k = u->getch();
            if(pos < secSize){
                h->first()[pos] = k;
            }else {
                if(pos==secSize)
                    u->printfn("First sector loaded. Max=%d",max);
                h->write()[curr++] = k;
                if(curr >= secSize){
                    u->printfn("Addr %d / %d. Max=%d",writeAddr, pos,max);
                    int err = flash.writeToFlash(writeAddr,h->uwrite(),curr);
                    if(err){
                        u->printfn("\r\nErrorWrite: %d\r\n",err);
                        break;
                    }
                    h->clearWrite();
                    writeAddr += curr;
                    curr = 0;
                }
            }
            pos++;
        }
    }

    if(pos == m_fullSize){
        int was = curr;
        if(curr){
            if(curr<65)
                curr = 64;
            else if(curr < 128)
                curr = 128;
            else if(curr < 256)
                curr = 256;
            else
                curr = 1024;


            u->printfn("Write last sector %d (realsize = %d). Max=%d",curr,was, max);
            int err = flash.writeToFlash(writeAddr,h->uwrite(),curr);
            if(err){
                u->printfn("\r\nErrorWrite: %d\r\n",err);
                pos = 0;
            }
        }

        if(pos){
            u->printfn("Write First Sector at 0x%X",startFirmWare);
            int err = flash.writeToFlash(startFirmWare,h->ufirst(),pos >= secSize ? secSize : pos);
            if(err){
                u->printfn("\r\nErrorWrite: %d\r\n",err);
                pos = 0;
            }
        }
    }

    while(pos < m_fullSize && tick()<bigTimeout){
        if(u->kbhit()){
            u->getch();
        }
    }

    return pos == m_fullSize;
}

void RenewLogic::clearTick()
{
    m_startTick = m_tick;
}

const char *RenewLogic::rcvCmd(bool isVopros)
{
    *m_lineBuf = 0;
    int pos = 0;
    while(tick() < bigTimeout){
        if(u->kbhit()){
            char k = u->getKey();
            if(!k)
                continue;
            if(isVopros){
                if(k=='?')
                    continue;
                else
                    isVopros = false;
            }
            if(k=='\r'){
                u->puts("\r\n");
            }else{
                u->putch(k);
            }
            if(k=='\r' || k=='\n'){
                if(pos){
                    m_lineBuf[pos] = 0;
                    return m_lineBuf;
                }
            }else if(k==127 || k==8){
                if(pos > 0){
                    pos--;
                }
            }else{
                if(pos + 0u >= sizeof(m_lineBuf)-2){
                    break;
                }
                m_lineBuf[pos++] = k;
            }
        }
    }
    *m_lineBuf = 0;
    return m_lineBuf;
}
