# IncV3 Bench — учебный стенд (LPC824 + ISM330DLC)

Учебный/диагностический стенд для платы **IncV3** (новый угломер KOBUS).
Репозиторий состоит из двух частей, которые работают в паре:

| Папка | Что это | Язык / сборка |
|-------|---------|---------------|
| [`newinc/`](newinc/) | **Прошивка** микроконтроллера LPC824. Читает датчик ISM330DLC по SPI и отвечает на текстовые команды по RS485/RTT. | C/C++, CMake + `arm-none-eabi-gcc` |
| [`incctl/`](incctl/) | **Пульт** — терминальный TUI-клиент (в стиле Claude Code: окно вывода + строка ввода с палитрой `/команд`). Управляет прошивкой по сети. | Rust, `cargo` |

```
Вы (incctl, TUI)  ──TCP──►  USR-CANET200  ──RS485──►  плата IncV3 (newinc)
                                                       LPC824 ──SPI──► ISM330DLC (IMU)
```

Прошивка говорит на текстовом строчном протоколе — он описан в
[`newinc/docs/PROTOCOL.md`](newinc/docs/PROTOCOL.md). `incctl` — это хост-клиент этого протокола.

---

## Железо (вкратце)

- **МК:** NXP **LPC824M201JDH20** — ARM Cortex-M0+, 32 КБ flash / 8 КБ RAM, тактирование IRC 12 МГц.
- **Датчик:** ST **ISM330DLC** — 6-осевой IMU (акселерометр + гироскоп + температура), SPI 4-wire.
- **Связь:** RS485 (трансивер MAX14783), полудуплекс, 115200 8N1.
- **Отладка/прошивка:** SWD через **SEGGER J-Link**.

Полное описание железа — [`newinc/docs/DEVICE.md`](newinc/docs/DEVICE.md), распиновка —
[`newinc/pinout.md`](newinc/pinout.md), схема — `newinc/docs/IncV3_schematic.pdf`.

> Можно ли что-то делать **без платы?** Да: прошивку можно собрать и прогнать её логику
> юнит-тестами на ПК, а `incctl` — собрать и прогнать его тесты. Реальное подключение к
> датчику нужно только чтобы увидеть живые данные. См. разделы ниже.

---

## 1. Что нужно установить (зависимости)

### Для прошивки `newinc/`
- **arm-none-eabi-gcc** (ARM GCC toolchain) + **cmake** + **make** — собрать прошивку.
- **SEGGER J-Link Software Pack** (даёт `JLinkExe`, `JLinkRTTLogger`, `JLinkGDBServer`, `JLinkRTTClient`)
  — прошить плату и читать логи по SWD. Скачать: <https://www.segger.com/downloads/jlink/>
  → «J-Link Software and Documentation Pack».
- **g++** (обычный, для ПК) — гонять юнит-тесты логики прошивки без железа.

### Для пульта `incctl/`
- **Rust** (компилятор + cargo). Ставится одной командой через rustup: <https://rustup.rs>
  ```bash
  curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs | sh
  ```
- *(опционально)* **python3** — нужен только одному скрипту `incctl/tools/tui_snapshot.py` (снимок
  экрана TUI); ему поставь pip-пакеты: `pip3 install pyte pexpect`. Скрипты в `newinc/tools/`
  (`canet_read.py`, `canet_cmd.py`, `gen_ism330_regs.py`) — на чистой стандартной библиотеке,
  ставить ничего не надо.

### Команды установки по системам

**Debian / Ubuntu:**
```bash
sudo apt update
sudo apt install gcc-arm-none-eabi libnewlib-arm-none-eabi cmake make build-essential python3
# libnewlib-arm-none-eabi ОБЯЗАТЕЛЕН: прошивка линкуется с newlib (libc_nano.a), а в Debian/Ubuntu
# этот пакет — лишь "Recommends" к gcc-arm-none-eabi, и без него линковка падает.
# Rust — через rustup (см. выше); J-Link — скачать пакет с segger.com
```

**Arch / Manjaro:**
```bash
sudo pacman -S arm-none-eabi-gcc arm-none-eabi-newlib cmake make base-devel python rust
# J-Link: пакет jlink-software-and-documentation из AUR, либо .tar.gz с segger.com
```

**Fedora:**
```bash
sudo dnf install arm-none-eabi-gcc-cs arm-none-eabi-newlib cmake make gcc-c++ python3 rust cargo
# J-Link — скачать пакет с segger.com
```

**macOS (Homebrew):**
```bash
brew install --cask gcc-arm-embedded     # arm-none-eabi-gcc
brew install cmake make
brew install --cask segger-jlink         # J-Link
brew install rustup && rustup-init       # Rust (формула называется rustup, ставит rustup-init)
```

**Windows:** проще всего работать через **WSL2 (Ubuntu)** и пользоваться командами Debian/Ubuntu
выше. Нативно: установить «Arm GNU Toolchain» (arm-none-eabi) + CMake + J-Link installer с сайтов
производителей и Rust через `rustup`.

Проверить, что всё на месте:
```bash
arm-none-eabi-gcc --version
cmake --version
cargo --version
JLinkExe -? 2>/dev/null | head -1     # если установлен J-Link pack
```

---

## 2. Прошивка `newinc/`

### Собрать
```bash
cd newinc
./build.sh                 # Release -> build/incv3stand.{elf,bin,hex}
./build.sh Debug           # Debug-вариант
```
Образ должен влезать в 32 КБ flash (сейчас ≈16 КБ). Размер печатается в конце сборки.

### Прошить на плату (нужен J-Link + плата)
```bash
./flash.sh                 # собрать + прошить через J-Link (SWD) + запустить
```
> `flash.sh` сам переходит в `newinc/` перед запуском J-Link. Если зовёшь `JLinkExe` вручную
> с `tools/flash.jlink` — делай это из каталога `newinc/` (путь к образу там относительный).

### Смотреть логи с работающей платы
```bash
./tools/rtt.sh                          # живой лог по RTT (J-Link/SWD)
./tools/canet_read.py [host] [port]     # лог по RS485 через мост CANET200
```

### Проверить, что J-Link видит микроконтроллер
```bash
JLinkExe -CommandFile <(printf 'si SWD\nspeed 4000\ndevice LPC824M201\nconnect\nmem32 0x400483F8 1\nexit\n') -NoGui 1
# DEVICE_ID @ 0x400483F8 должен быть 0x00008242 = LPC824M201JDH20
```

### Без платы: юнит-тесты логики на ПК
```bash
cd newinc
make -C test run           # собирает обычным g++ и гоняет тесты (proto/params/telemetry/...)
```

Подробное описание прошивки, ключевые факты (⚠️ SPI Mode 3, F_CPU=12 МГц и т.д.), структура
исходников и как её развивать — в [`newinc/CLAUDE.md`](newinc/CLAUDE.md).

---

## 3. Пульт `incctl/` (TUI)

### Собрать и протестировать
```bash
cd incctl
cargo build --release      # -> target/release/incctl (один бинарник)
cargo test                 # ~67 юнит-тестов (парсер протокола, транспорт, каталог команд, UI)
```

### Запустить TUI (нужна плата + мост CANET200)
```bash
./target/release/incctl --tcp 10.11.12.19:20003        # RS485 ↔ TCP мост CANET200 (115200 8N1)
# ./target/release/incctl --serial /dev/ttyUSB0 115200 # через USB-адаптер (заготовка)
```
- Нажми `/` — откроется палитра команд (фильтр по мере ввода). Enter — отправить.
- Команды-имена транслируются в примитивы прошивки: `/accel /gyro /temp /angles /imu /rate
  /range /filter /power /zero /regs /reg /info /reset /save /preset` … полный каталог —
  в [`newinc/docs/PROTOCOL.md`](newinc/docs/PROTOCOL.md).

### Headless-режим (скриптовая проверка, без TUI)
```bash
./target/release/incctl --tcp 10.11.12.19:20003 --probe 'ping; get xl.odr; set xl.odr 416; reg get 0x0f; read'
```
Шлёт команды по очереди (с паузами — обязательно на полудуплексе) и печатает разобранный ответ.
Удобно как сквозной тест железа. Пример сессии — `newinc/docs/sample_bench_session.txt`.

Подробности про TUI (раскладка, модули) — в [`incctl/README.md`](incctl/README.md).

---

## ⚠️ Важно про RS485 (проверено на железе)

- **Полудуплекс = строгий «вопрос-ответ».** Отправил команду → дождался ответа → следующая.
  Нельзя слать пачкой: команда хоста столкнётся на шине с ответом устройства → мусор. TUI и
  `--probe` делают паузы сами.
- **Шум на холостой линии.** Без bias-резисторов пара A/B «висит» и приёмник ловит мусорные
  байты. Это лечится софтом (фильтрация на стороне устройства и хоста). Для чистого канала —
  поставить bias-резисторы на A/B либо включить смещение в настройках CANET200.

---

## Структура репозитория

```
.
├── README.md          # этот файл
├── .gitignore
├── newinc/            # ПРОШИВКА (LPC824)
│   ├── build.sh           # сборка
│   ├── flash.sh           # сборка + прошивка через J-Link
│   ├── CMakeLists.txt
│   ├── arm-none-eabi-lpc824.cmake   # toolchain-файл
│   ├── src/               # исходники прошивки
│   ├── shared/            # HAL (LPCOpen lpc_chip_82x + system/startup)
│   ├── linker/            # скрипты линковки (плоский образ @0x0000)
│   ├── test/              # юнит-тесты логики на ПК (g++, без ARM)
│   ├── tools/             # rtt.sh, canet_read.py, flash.jlink, генератор карты регистров
│   ├── docs/              # ВСЯ инфа по железу (даташиты, схема, протокол, карта регистров)
│   ├── pinout.md
│   └── CLAUDE.md          # подробное описание прошивки
└── incctl/            # ПУЛЬТ (Rust TUI)
    ├── Cargo.toml
    ├── src/
    ├── tools/
    └── README.md
```

## Куда смотреть дальше (документация)

- [`newinc/CLAUDE.md`](newinc/CLAUDE.md) — прошивка: что это, железо, ключевые факты, структура, как развивать.
- [`newinc/docs/DEVICE.md`](newinc/docs/DEVICE.md) — описание платы и компонентов.
- [`newinc/docs/PROTOCOL.md`](newinc/docs/PROTOCOL.md) — текстовый протокол (контракт между прошивкой и `incctl`).
- [`newinc/docs/ISM330DLC_capabilities.md`](newinc/docs/ISM330DLC_capabilities.md) — что умеет датчик простыми словами.
- [`newinc/docs/ISM330DLC_registers.md`](newinc/docs/ISM330DLC_registers.md) — полная карта регистров.
- [`incctl/README.md`](incctl/README.md) — устройство TUI.
