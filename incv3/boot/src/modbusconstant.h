#ifndef MODBUSCONSTANT_H
#define MODBUSCONSTANT_H


#define MB_BROADKAST_WEAK                243
#define MB_BROADKAST_STRONG              0
#define MB_MAXDATALEN                    240

#define MB_RegAngle001X                  5
#define MBADDR_CURRENTID_SLEEP           0x1000     // всегда читается как текущий ID - ответ происходит через sleep(ID). маскируется по 0x1001
#define MBADDR_SETSILIENT                0x1001     // если сюда записть ID - то датчик перестанет реагирвать на бродкаст от 243
#define MBADDR_CURRENTID_STD             0x1002     // всегда читается как текущий ID - можно вписать (бродкаст 243 не работает никогда)
#define MBADDR_CURRENTID_ANY             0x1003     // всегда читается как текущий ID - можно вписать (бродкаст 243 работает всегда) ****
#define MBADDR_ANGE_VERSION              0x1004     // стандартная магия определния датчика угла наклона = 0xb46d . маскируется по 0x1001
#define MBADDR_BOOTLOADER_ON             0x1005     // доступ к этой ячейке отключает таймаут загрузчика
#define MBADDR_TICKVARH                  0x1006     //
#define MBADDR_TICKVARL                  0x1007     //
#define MBADDR_CONFIG_FLASH              0x1100     //..0x1500 - 1kb - чтение конфиг-флешки по адресам 7C00..8000 - запись пока не реализована
#define MBADDR_PROC_UNIQ_ID_XOR          0x17FF     // UNIQ_ID XORed bytes
#define MBADDR_PROC_UNIQ_ID              0x1800     //..0x1810 - UNIQ_ID bytes
#define MBADDR_FLASH_ID                  0x1820     //         - FLASH-ID
#define MBADDR_STATUS_FLASHOPER          0x1A00     //         - статус последней операции работы с флешем (код возврата)
#define MBADDR_PROGRAMM_STATUS           0x1A01     //         - programm Status.  bit 0 - magic, 1 - erase, 2 - load 1 sector, 3 - write second sector, 4 - write last sector, 5 - write first sector, 6 - all loaded, 7 - error fixed
#define MBADDR_MAGIC1                    0x1A30     //         - writeMagic1 0x4B65
#define MBADDR_MAGIC2                    0x1A31     //         - writeMagic1 0x726E  после выставления магии - все FLASH/PRG переменные зануляются.
#define MBADDR_IS_MAGIC                  0x1A32     //         - if magicok = 0xFF else (битовая маска от magic) - запись сюда сбрасывает магию
#define MBADDR_START_APP                 0x1A33     // запись != 0 запускает прошиву


//эти регистры работают только когда магия в апогее
#define MBADDR_SET_SIZE                  0x1F00     //         - size of firmware - при записи - если prgStatus & erase == 0 - происходит erase, prgStatus |= erase
#define MBADDR_CURRENT_ADDRESS           0x1F02     //         - current flash address
#define MBADDR_DATA                      0x2000     //.. - flash write (must write from (0x2000 + [102]) by 1-250 bytes (CMD 0x10)



#define MB_PRGSTAT_MAGIC                 (1<<0)   //
#define MB_PRGSTAT_ERASE                 (1<<1)   //
#define MB_PRGSTAT_LOAD1                 (1<<2)   //
#define MB_PRGSTAT_WRITE2                (1<<3)   //
#define MB_PRGSTAT_WRITE_LAST            (1<<4)   //
#define MB_PRGSTAT_WRITE_FIRST           (1<<5)   // пишется в самом конце
#define MB_PRGSTAT_ALL_LOADED            (1<<6)   //
#define MB_PRGSTAT_ERROR                 (1<<7)   // если есть этот бит - то все остальные операции не работают (можно сбросить)

#define MB_PRGSTAT_ISDONE(a)             ( !((a) & MB_PRGSTAT_ERROR) && ((a) & MB_PRGSTAT_WRITE_FIRST) )


#define MB_VERISON_MAGIC                  0xb46d
#define MB_PRG_MAGIC1                     0x4B65
#define MB_PRG_MAGIC2                     0x726E
#define MB_OK_MAGIC                       0xFF

#endif // MODBUSCONSTANT_H
