#ifndef MODBUSANGLECONSTS_H
#define MODBUSANGLECONSTS_H



#define MBAC_ID
#define MBAC_ANGLE001_X
#define MBAC_ANGLE001_Y
#define MBAC_ANGLE001_XY
#define MBAC_TEMPERATURE
#define MBAC_ANGLE_X
#define MBAC_ANGLE_Y
#define MBAC_ANGLE_XY
#define MBAC_TICK
#define MBAC_RAW_G_X
#define MBAC_RAW_G_Y
#define MBAC_RAW_G_Z
#define MBAC_RAW_T
#define MBAC_1G_CONST
#define MBAC_SCALE_G
#define MBAC_FILTER_EXP
#define MBAC_STAT_MIN_G_X
#define MBAC_STAT_MAX_G_X
#define MBAC_STAT_JIT_G_X
#define MBAC_STAT_MIN_G_Y
#define MBAC_STAT_MAX_G_Y
#define MBAC_STAT_JIT_G_Y
#define MBAC_STAT_MIN_G_Z
#define MBAC_STAT_MAX_G_Z
#define MBAC_STAT_JIT_G_Z
#define MBAC_STAT_MIN_G_T
#define MBAC_STAT_MAX_G_T
#define MBAC_STAT_JIT_G_T
#define MBAC_COEFT_OFFSET
#define MBAC_COEFT_MUL
#define MBAC_COEFT_DIV
#define MBAC_ABSOLUTE_ANGLE_X
#define MBAC_ABSOLUTE_ANGLE_Y
#define MBAC_ABSOLUTE_ANGLE_Z
#define MBAC_OFFSET_ANGLE001_X
#define MBAC_OFFSET_ANGLE001_Y
#define MBAC_OFFSET_ANGLE001_Z
#define MBAC_SET_THIS_ZERRO             //0 - сброс, сколько вписали - столько ms и аггрегировать
#define MBAC_SENSOR_FREQUENCY
#define MBAC_SENSOR_HALF_FILTER
#define MBAC_SENSOR_RESET
#define MBAC_REQUEST_BOOTLOADER
#define MBAC_VERSION
#define MBAC_MAGIC1
#define MBAC_MAGIC2
#define MBAC_PROG_ACTION                // 1 - save all, 3456 - set default, если включен countdown - игнор
#define MBAC_RESET_COUNTDOWN            // если происходит запись в суровые регистры - то идет обратный отсчет тут в мс до авто сброса
#define MBAC_RS_BAUDRATE                // во временной памяти
#define MBAC_RS_PARITY
#define MBAC_RS_STOPBITS
#define MBAC_RS_PROTOCOL                // 'A' - эмуляция другого 'T' - эмуляция текстового датчика
#define MBAC_RS_STARTCONFIG             // запускает countdown
#define MBAC_SWAP_XY                    // swap, invert, mul, div, offset
#define MBAC_INVERT_ANGLE_X
#define MBAC_INVERT_ANGLE_Y
#define MBAC_MUL_ANGLE_X
#define MBAC_MUL_ANGLE_Y
#define MBAC_DIV_ANGLE_X
#define MBAC_DIV_ANGLE_Y
#define MBAC_UNIQ_XORED
#define MBAC_UNIQ_ID_BEGIN
#define MBAC_CONFIG_FLASH_BEGIN

enum RsConstants{
    RsConstAngleVersionOld   = 0xdbae,
    RsConstAngleVersionOld2  = 0xdbaf,
    RsConstAngleVersionOld3  = 0xdbb0,
    RsConstAngleVersionOld4  = 0xdbb1,
    RsConstAngleVersion      = 0xdbb2,
    RsConstMagic1 = 0x23A5,
    RsConstMagic2 = 0x853E,
    RSConstWeakMagic = 0xbaba,
    RsConstSetDefault = 3456,
    RsConstSetFactoryDefault = 5781,
    RsConstBroadcatWeak = 243,
    RsConstPlatformDev = 55,
    RsConstTowerDev = 33,
};

enum RsRegisters{
    RegId = 0,
    RegSetSilient,
    RegIdStd,
    RegIdAny,
    RegVersion,
    RegAngle001X,
    RegAngle001Y,
    RegAngle001Xy,
    RegTemperature,
    RegAngleX,
    RegAngleY,
    RegAngleZ,
    RegTick_L,
    RegTick_H,
    RegRawGX,
    RegRawGY,
    RegRawGZ,
    RegRawT,
    RegConstG1,
    RegScaleG,
    RegStatMinGX,
    RegStatMaxGX,
    RegStatJitGX,
    RegStatMinGY,
    RegStatMaxGY,
    RegStatJitGY,
    RegStatMinGZ,
    RegStatMaxGZ,
    RegStatJitGZ,
    RegStatMinGT,
    RegStatMaxGT,
    RegStatJitGT,
    RegStatCount,
    RegAbsoluteAngleX,
    RegAbsoluteAngleY,
    RegAbsoluteAngleZ,
    RegConfigSaveCount,
    RegUniqXored,
    RegUniqIdBegin,
    RegUniqIdEnd = RegUniqIdBegin + 15,

    RegAdxlStarts,
    RegHardwareVersion,
    RegFastReboot,


    RegCoefTOffset=0x100,
    RegCoefTMul,
    RegCoefTDiv,
    RegOffsetAngle001X,
    RegOffsetAngle001Y,
    RegOffsetAngle001Z,
    RegSetThisZerro,
    RegSetAutoSendMs,
    RegSensorGLevel,
    RegSensorFrequency,
    RegSensorHalfFilter,
    RegFilterExp,
    RegSensorReset,
    RegSwapXy,
    RegInvertAngleX,
    RegInvertAngleY,
    RegInvertAngleZ,
    RegMulAngleX,
    RegMulAngleY,
    RegAxeAffect,
    RegDivAngleX,
    RegDivAngleY,
    RegAxeSwap,

    RegRawZerroX,
    RegRawZerroY,
    RegRawZerroZ,
    RegRawAnisotropyXPositive,
    RegRawAnisotropyXNegative,
    RegRawAnisotropyYPositive,
    RegRawAnisotropyYNegative,
    RegRawAnisotropyZPositive,
    RegRawAnisotropyZNegative,

    RegRequestBootloader = 0x234,

    RegMyId = 0x240,
    RegSilientUniqStart,    //запись в этот регистр чужого значения - полный игнор (без ответа). сбрасываем после конца обработки пакета
    RegSilientUniqTime = RegSilientUniqStart + 16,  //запись 0 - включает датчик (ms = 8*value), > 0 - говорит на сколько миллисекунд заткнуться, если мой uniq, если <0 - насколько заткнутсья если не мой uniq
    RegSetIdIfUniq,         // проставляем id не зависимо от magic (вместе с записью в память)
    RegSleepUniqXor4,       //спим xor/4 ms (и при чтении и при записи)
    RegSleepUniqFirst4,      //спим последний байт uniq / 4 (и при чтении и при записи)

    RegConfigFlashBegin = 0x1000,
    RegConfigFlashEnd = RegConfigFlashBegin + 1023,

    RegRsBaudrate100 = 0x2000,
    RegRsParity,
    RegRsStopbits,
    RegRsProtocol,
    RegRsStartConfig,

    RegMagic1=0x2500,
    RegMagic2,
    RegWeakMagic,
    RegResetCountdown,

    RegProgAction = 0x2700,

    RegAiArgument0 = 0x3000,    //аргументы для команды, после старта тут 0. после команды - не трогаем
    RegAiArgument1,
    RegAiArgument2,
    RegAiArgument3,
    RegAiCmd,                    //шлем сюда комманду для хитрых действий (после записи выполняем команду сразу)
    RegAiIndex,                  //при блочном чтении или записи - читаем тут на случай небоходимости
    RegAiResultCode,             //единичный/суммарный результат (при старте = 0, ошибка = 0)
    RegAiResultLen,              //сколько данных реально собрано/обработано
    RegAiStatusSequence,         //при начале выполнения |1, при конце выполнения ++
    RegAiDataBegin = 0x3010,     //начало данных
    RegAiDataLast = RegAiDataBegin + 0x400 - 1,      //конец данных включительно (1024 слова max)

    //RegAiStreamPackNumber = 0x3800 - 1, //можно менять программно, но при чтении последнего байта m_ai.data[addr - RegAiDataBegin] происходит автоинкремент (номер пакета % 16)
    //RegAiStreamPackData,
    //RegAiStreamPackReady = RegAiStreamPackData + 64,    //пишет какой пакет уже готов. (если RegAiStreamPackNumber != RegAiStreamPackReady - можно читать следующий)

    RegAiStreamPrevNumber = 0x3800-2, // какой пакет пытались прочитать предыдущей командой
    RegAiStreamPackReady,             // пишет какой пакет уже готов.
    RegAiStreamAddressArray,          //с какого адреса начинаем чтение  - тот пакет и отдаем. Первым словом - адрес, потом данные, потом ReadyPack
    RegAiStreamAddressLast = RegAiStreamAddressArray + 32 - 1,
    RegAiStreamPackDataLast = RegAiStreamAddressLast + 128,
    //ReadFrom[RegAiStreamAddressArray+INDEX], LEN 66
    //GET: INDEX, DATA[64], READY

};

const int RegFirstConfig = RegCoefTOffset;
const int RegLastConfig = RegRawAnisotropyZNegative;

enum AiCmd{
    CmdNone    = 0,
    CmdFillG   = 1,
    CmdStreamG = 2,
};


#endif // MODBUSANGLECONSTS_H
