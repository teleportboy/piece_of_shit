# IncV3 — распиновка LPC824M201JDH20 (TSSOP20)

Подтверждено по схеме `docs/IncV3_schematic.pdf` и Switch Matrix старой прошивки.
Все GPIO на порту 0 (`PIO0_x`). На железе проверено: WHO_AM_I=0x6A читается, данные идут.

| Pin | PIO | SWM/функция | Нет | Подключение | В прошивке |
|----:|-----|-------------|-----|-------------|------------|
| 1  | PIO0_23 | SPI0_MOSI (movable) | SPI0_MOSI | ISM330 SDA/SDI | `PIN_SPI_MOSI` |
| 2  | PIO0_17 | SPI0_MISO (movable) | SPI0_MISO | ISM330 SDO    | `PIN_SPI_MISO` |
| 3  | PIO0_13 | SPI0_SCK (movable)  | SPI0_SCK  | ISM330 SCL    | `PIN_SPI_SCK` |
| 4  | PIO0_12 | SPI0_SSEL0 (movable)| SPI0_SSEL | ISM330 CS (act.low) | `PIN_SPI_SSEL` *(=ISP-пин)* |
| 9  | PIO0_11 | U0_RXD (movable)    | RXD0      | MAX14783 RO   | `PIN_UART_RXD` |
| 10 | PIO0_10 | GPIO out            | WD_RES    | TPS3823 WDI   | `PIN_WD_KICK` |
| 11 | PIO0_15 | GPIO out            | DE/RE     | MAX14783 DE+/RE | `PIN_RS485_DE` (1=TX,0=RX) |
| 15 | —       | VDD                 | +3.3V     | питание | — |
| 16 | —       | VSS                 | GND       | земля | — |
| 17 | —       | VREFN               | GND       | опорное ADC− | — |
| 18 | —       | VREFP               | +3.3V     | опорное ADC+ | — |
| 20 | PIO0_14 | U0_TXD (movable)    | TXD0      | MAX14783 DI   | `PIN_UART_TXD` |
| —  | PIO0_0  | GPIO / ACMP         | INC_PWR/IR? | (IR204A?) | не используется |
| —  | PIO0_1  | GPIO out            | INC_PWR   | SY6283 EN     | `PIN_INC_PWR` (1=датчик вкл) |
| —  | PIO0_2  | SWDIO (fixed)       | SWDIO     | J1 SWD | — |
| —  | PIO0_3  | SWCLK (fixed)       | SWCLK     | J1 SWD | — |
| —  | PIO0_4  | GPIO in             | INT1      | ISM330 INT1 (data-ready) | (поллинг STATUS_REG; INT1 не задействован) |
| —  | PIO0_5  | RESET (fixed)       | RESET     | J1 RESET | — |
| —  | PIO0_8  | XTALIN (fixed)      | XTALIN    | кварц 12 МГц | не используется (тактирование от IRC 12 МГц) |
| —  | PIO0_9  | XTALOUT (fixed)     | XTALOUT   | кварц 12 МГц | не используется |

## Switch Matrix (так настраивает прошивка через `Chip_SWM_MovablePinAssign`)
```
U0_TXD    -> PIO0_14      SPI0_SCK   -> PIO0_13
U0_RXD    -> PIO0_11      SPI0_MOSI  -> PIO0_23
SPI0_SSEL0-> PIO0_12      SPI0_MISO  -> PIO0_17
SWDIO/SWCLK/RESET — фиксированные функции (PINENABLE0), не трогаем.
```

## Замечания
- **PIO0_12 (CS)** — это ещё и ISP-пин загрузчика LPC824. На сбросе подтянут вверх
  (внутренний pull-up по умолчанию) → нормальная загрузка, не ISP.
- **DE/RE (PIO0_15)** — на плате 10k pull-down → по умолчанию приём (безопасно).
- **WD_RES (PIO0_10)** — тоглить чаще ~1.6 c, иначе TPS3823 сбросит МК. Прошивка тоглит каждые 50 мс.
- **Кварц 12 МГц есть**, но прошивка работает на внутреннем IRC 12 МГц (PLL не используется,
  `SystemInit()` не вызывается). При желании поднять частоту — настроить PLL и пересчитать
  `SPI0_DIV`, делитель UART и SysTick.
