# CLAUDE.md — IncV3 ISM330DLC register-dump stand

Руководство для Claude Code при работе с прошивкой стенда IncV3.

## Что это

Диагностический **стенд** (bring-up firmware) для платы **IncV3** (новый угломер KOBUS).
Задача стенда — показать «весь функционал устройства как железо»:
- читает **WHO_AM_I** и проверяет связь по SPI с датчиком,
- **выводит ВСЕ регистры** ISM330DLC (адрес, значение, reset, пометка изменённых),
- читает живые данные: акселерометр (mg), гироскоп (mdps), температура (°C) + STATUS,
- весь вывод дублируется в **два канала**: RS485/UART → CANET200 и **SEGGER RTT** (J-Link/SWD).

Это НЕ финальная прошивка угломера (без atan2/Modbus-протокола углов) — это испытательный
стенд, на котором удобно изучать датчик и развивать софт. Финальную логику угла (atan2 + Modbus)
можно надстроить поверх проверенного HAL этого стенда. (Старая прошивка угломера `incv3` в этот
репозиторий не входит — здесь только стенд; весь нужный HAL лежит в `shared/`.)

## Железо (кратко; подробно — `docs/DEVICE.md`)

- **МК**: NXP **LPC824M201JDH20** (Cortex-M0+, TSSOP20, 32KB Flash / 8KB RAM).
  Device ID `0x00008242` подтверждён по SWD. Тактирование — IRC **12 МГц** (без PLL).
- **Датчик**: ST **ISM330DLC** (6-осевой IMU), SPI 4-wire, **WHO_AM_I=0x6A**.
- **RS485**: **MAX14783**, направление DE/RE на PIO0_15.
- **Прочее**: watchdog TPS3823 (PIO0_10), питание датчика SY6283 (INC_PWR=PIO0_1),
  DC-DC K7803 от кабеля RS485, кварц 12 МГц, IR204A, SWD-разъём J1.
- Полная распиновка — `pinout.md`.

## ⚠️ Ключевые факты (проверено на железе)

1. **SPI = Mode 3 (CPOL=1, CPHA=1)**, НЕ Mode 0. Старый драйвер ADXL363 был Mode 0 — для
   ISM330DLC это неверно. С Mode 3 WHO_AM_I=0x6A читается корректно (`docs/sample_rtt.log`).
2. **F_CPU = 12 МГц** (IRC). `SystemInit()` НЕ вызывается (не определены `__USE_CMSIS`/`__USE_LPCOPEN`).
   От этого зависят: `SPI0_DIV = F_CPU/SPI_HZ - 1`, делитель UART, `SysTick_Config(F_CPU/1000)`.
3. **ISM330DLC не имеет битов включения осей** — акселерометр/гироскоп включаются установкой
   ODR в CTRL1_XL / CTRL2_G. Конфиг: CTRL3_C=0x44 (BDU+IF_INC), CTRL4_C=0x04 (I2C off).
4. **PIO0_12 (CS)** = ISP-пин LPC824, но pull-up по умолчанию → грузится нормально.
5. Образ линкуется **плоско с 0x0000** (без загрузчика), прошивается напрямую J-Link.
   В векторе [7] лежит NXP-чексумма (`__valid_user_code_checksum`) — линкер считает её сам.

## Сборка / прошивка / логи

```bash
./build.sh              # сборка (Release) -> build/incv3stand.bin/.hex/.elf
./flash.sh              # сборка + прошивка через J-Link + запуск
./tools/rtt.sh          # живой просмотр логов по RTT (J-Link/SWD)
./tools/canet_read.py [host] [port]   # логи по RS485 через CANET200 (по умолч. 10.11.12.19:20003)
```

Альтернатива RTT (как в magican2):
```bash
JLinkGDBServer -device LPC824M201 -if SWD -speed 4000 -nogui   # терминал 1
JLinkRTTClient                                                 # терминал 2
```

Проверка подключения J-Link к МК:
```bash
JLinkExe -CommandFile <(printf 'si SWD\nspeed 4000\ndevice LPC824M201\nconnect\nmem32 0x400483F8 1\nexit\n') -NoGui 1
# DEVICE_ID @ 0x400483F8 должен быть 0x00008242 = LPC824M201JDH20
```

## Структура проекта

```
newinc/
├── CLAUDE.md                  # этот файл
├── pinout.md                  # распиновка МК (проверена)
├── CMakeLists.txt             # плоская сборка (один образ @0x0000)
├── build.sh / flash.sh        # сборка / сборка+прошивка
├── arm-none-eabi-lpc824.cmake # toolchain
├── docs/                      # ВСЯ информация об устройстве
│   ├── DEVICE.md              #   обзор железа
│   ├── IncV3_schematic.pdf    #   схема (KiCad) + schematic_*.png рендеры
│   ├── ISM330DLC_datasheet.pdf, LPC82x_datasheet.pdf
│   ├── ISM330DLC_capabilities.md # ЧТО УМЕЕТ ДАТЧИК простыми словами (что читать/настраивать)
│   ├── ISM330DLC_registers.md #   полная карта регистров (генерируется)
│   ├── ism330dlc_regmap.json  #   структурированные данные (источник для генератора)
│   └── sample_rtt.log         #   пример вывода стенда
├── linker/
│   ├── stand.ld               # главный скрипт (INCLUDE двух ниже)
│   ├── stand_memory.ld        # MEMORY: Flash@0x0000 32K, RAM 8K
│   └── stand_library.ld       # GROUP(libgcc.a libc_nano.a)
├── shared/                    # самодостаточный HAL (LPCOpen lpc_chip_82x + system) — внешних зависимостей нет
├── src/
│   ├── main.cpp               # стенд: init -> WHO_AM_I -> configure -> цикл (data + dump + WDT)
│   ├── board.h                # пины, F_CPU, конфиг (SPI mode/clock, baud, периоды)
│   ├── spi.cpp/.h             # polled SPI0 master, Mode 3, HW SSEL0
│   ├── uart0.cpp/.h           # UART0 (LPCOpen) + ручное DE/RE
│   ├── log.cpp/.h             # logPrintf -> UART + RTT одновременно
│   ├── ism330dlc.cpp/.h       # драйвер: probe/reset/configure/dumpAll/printLiveData
│   ├── ism330dlc_regs.h       # адреса + таблица ISM_REGS (генерируется)
│   └── rtt/                   # SEGGER RTT
└── tools/
    ├── gen_ism330_regs.py     # ism330dlc_regmap.json -> regs.h + registers.md
    ├── flash.jlink            # команды J-Link для прошивки
    ├── rtt.sh                 # захват RTT
    └── canet_read.py          # чтение RS485 через CANET200
```

## Регенерация карты регистров

`src/ism330dlc_regs.h` и `docs/ISM330DLC_registers.md` **генерируются** из
`docs/ism330dlc_regmap.json` (извлечено из даташита). Не править руками — править JSON и:
```bash
python3 tools/gen_ism330_regs.py
```

## Как развивать

- Добавить разбор битовых полей в дампе — данные уже есть в `docs/ism330dlc_regmap.json`
  (поле `detailRegisters[].fields`), можно расширить генератор.
- Интерактивные команды по UART (read/write reg, смена ODR/FS) — добавить RX-обработчик в `uart0`.
- INT1 (PIO0_4) вместо поллинга STATUS_REG — настроить `INT1_CTRL` (0x0D) и PININT.
- FIFO, гироскоп-фильтры, OIS, user-offset (X/Y/Z_OFS_USR) — регистры уже в карте.

## Стиль кода (embedded C/C++)

- camelCase для функций/переменных, UPPER_SNAKE для `#define`, PascalCase для типов.
- Отступ 4 пробела, `{` на той же строке, обязательные скобки в if/for/while.
- Только C++ касты (`static_cast`), без голых магических чисел (использовать `#define`/const).
- `-fno-exceptions -fno-rtti`, без heap (`CPP_NO_HEAP`), без глобальных C++ конструкторов
  (`__libc_init_array` отключён) — состояние в локальных/POD-переменных.
- Debug-вывод только через `logPrintf`/`logStr` (одна транзакция UART на строку — не дёргать
  DE/RE на каждый символ).

## Процесс

После изменений: `./build.sh` (должно собраться, влезть в 32K/8K) → `./flash.sh` → `./tools/rtt.sh`
(проверить WHO_AM_I=0x6A и осмысленные данные: покой ≈ 1g по одной оси, гиро ≈ 0, темп ≈ комнатная).

## Интерактивный CLI-стенд (эволюция прошивки)

Прошивка теперь — **агент текстового строчного протокола** (не просто дамп регистров): принимает
команды по RS485/RTT и отвечает. Контракт: **`docs/PROTOCOL.md`**. Управляется из Rust/ratatui TUI
**`../incctl`** (палитра `/команд`, см. `../incctl/README.md`). Модули прошивки: `proto/params/
telemetry/events/cmd/store/led` + host-тесты в `test/` (native g++ через seam `src/ism_if.h`).
Что умеет датчик человеческим языком — `docs/ISM330DLC_capabilities.md`.

Запуск: `cd ../incctl && cargo build --release && ./target/release/incctl --tcp 10.11.12.19:20003`.
Headless-проверка: `incctl --tcp … --probe 'ping; get xl.odr; set xl.odr 416; reg get 0x0f'`.

### LED живости (IR204A, PIO0_0, active HIGH)
`src/led.cpp` — мигает: 3 вспышки на старте, heartbeat 1 Гц («жив»), блип на команду/телеметрию,
частое мигание при ошибке (WHO_AM_I≠0x6A). **IR204A инфракрасный (940нм) — глазом не видно,
видно через камеру телефона.**

### ⚠️ RS485 — рабочие правила (выяснено на железе)
- **Полудуплекс = строгий request/response с паузами.** Команда → ждать ответ → следующая.
  Пачкой разом нельзя: команда хоста столкнётся на шине с ответом устройства → мусор. TUI пейсит
  сам (команда на Enter), `--probe` и `tools/canet_cmd.py` — тоже.
- **Шум холостой линии** (A/B без bias «висят»): лечится софтом — RX-ISR принимает только ASCII
  команд-символы (НЕ фильтровать по framing/overrun-флагам — потеряешь команды); ответы обрамлены
  leading+trailing CRLF; хост шлёт `\n` перед командой. Парсер CLI игнорирует нераспознанные строки.
  Для чистого канала — bias-резисторы на A/B или смещение в настройках CANET200.
