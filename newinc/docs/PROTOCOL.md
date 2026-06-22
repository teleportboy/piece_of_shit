# IncV3 Bench Wire-Protocol Contract

> **Single source of truth** for both `newinc/proto.cpp` (firmware) and `incctl/src/proto.rs` (CLI).
> Both sides implement exactly this specification. Do not alter either implementation without
> updating this document first.

---

## Framing

One message = one line, `\n`-terminated (accept `\r\n`), ASCII/UTF-8.

- **CLI → device:** `<verb> [arg …]`
- **Device → CLI:** first token is a **tag**

---

## Tags (device → CLI)

```
ok   err   val   reg   tel   evt   cap   info   log   end
```

---

## Verbs (CLI → device) and Responses

```
ping                      -> ok pong fw=<v> who=0x6a up_ms=<n>
info                      -> info <k=v …> (1+ lines) ; end info
caps                      -> cap name=<n> kind=<param|action> group=<g> use=<core|useful|situational|niche> \
                                 access=<r|rw> type=<enum|int|bool> [unit=<u>] [vals=a,b,c|min=..|max=..]  (per param) ; end caps
get <param>               -> val <param>=<v> [unit=<u>]    | err <param> unknown
set <param> <v>           -> ok <param>=<v>                | err <param> range vals=<…>  | err <param> unknown
reg get <hex>             -> reg 0xNN=0xVV name=<NAME>
reg set <hex> <hex>       -> ok reg 0xNN=0xVV              | err reg addr
dump                      -> reg 0xNN=0xVV name=<NAME> [rst=0xVV chg=1] (×93) ; end dump
stream on [hz] [raw]      -> ok stream=on hz=<n> [raw=1] ; then tel … lines
stream off                -> ok stream=off
read                      -> one tel … line
reset                     -> ok reset
selftest xl|g             -> ok selftest <xl|g> <pass|fail> dx_mg=.. dy_mg=.. dz_mg=..
fifo off|snapshot|stream  -> ok fifo=<mode> [count=<n>]  (+ tel/reg lines for snapshot)
save                      -> ok save | err save
```

---

## Telemetry Line

```
tel ms=<n> [xl_mg=x,y,z] [g_mdps=x,y,z] [temp_c=<f>] [st=0xNN]
```

Decoded by default. With the `raw` flag, values are raw int16 LSB and keys become `xl=…` / `g=…` / `temp=…`.

---

## Event Line (async)

```
evt <wake|tap|6d|freefall|tilt> [axis=<x|y|z>] [kind=<single|double>] [face=<up|down|portrait|landscape>] ms=<n>
```

Event lines are asynchronous — they may appear between any command response lines.

---

## Errors

```
err unknown verb=<v>
err <param> unknown
err <param> range vals=<…>
err reg addr
```

Exactly one response line per command (telemetry/events excluded).

---

## Firmware Parameter Namespace

The only names `get` / `set` / `caps` accept:

```
xl.odr xl.fs xl.mode xl.lpf2 xl.hpcf            (accelerometer: ODR/range/power/LPF2/cutoff)
g.odr  g.fs  g.mode  g.lpf  g.hpf  g.hpcut       (gyroscope)
bdu ifinc                                        (data integrity; default on, normally hidden)
fifo.mode fifo.odr fifo.watermark fifo.dec_xl fifo.dec_g fifo.temp
tap.en tap.ths tap.axes tap.double
wake.ths wake.dur inact.en
ff.ths ff.dur
tilt.en orient.ths orient.4d
offset.x offset.y offset.z offset.weight
int1.drdy_xl int1.drdy_g int1.fth int1.wake int1.tap int1.ff int1.6d int1.tilt
```

Each param maps to a register field (addr/mask/shift) + value mapping (enum table or linear scale).
Source of truth for addresses/bits: `newinc/src/ism330dlc_regs.h` and `newinc/docs/ISM330DLC_registers.md`.

---

## CLI Named Command → Primitive Mapping

CLI-side catalog. Full list in spec §5.2.

```
/accel|/gyro|/temp|/angles|/imu|/status  -> stream on (+ view); /angles computes atan2 in CLI
/stop                                     -> stream off
/rate [accel|gyro] <hz>                   -> set xl.odr|g.odr <hz>
/range <g> /grange <dps>                  -> set xl.fs|g.fs
/filter [accel|gyro] <mode> /power …      -> set xl.lpf2|xl.hpcf|g.lpf|g.hpf , xl.mode|g.mode
/zero                                      -> read accel N× -> set offset.x|y|z
/offset <x y z|clear>                     -> set offset.*
/selftest [xl|g]                           -> selftest
/wake|/tap|/freefall|/tilt|/orient         -> set <detector>.* (+ int route) ; show evt
/int <event> <on|off>                      -> set int1.<event>
/fifo <mode>                               -> fifo <mode>
/record <file>                             -> CLI writes active stream to CSV
/watch <reg>                               -> CLI loops reg get <reg>
/regs                                       -> dump        /reg <addr> [val] -> reg get|set
/info /reset /save                          -> info|reset|save
/preset <inclinometer|imu|lowpower|motion>  -> group of set + stream
/raw                                        -> stream on … raw (toggle)   /hz <n> -> stream on <n>
/connect [host[:port]] /disconnect /help /quit  (CLI-local)
```

---

## Worked Session Example

The following transcript shows a typical interactive session (→ = CLI sends, ← = device responds,
`...` = async telemetry lines continuing until `/stop`).

```
→ ping
← ok pong fw=1.0 who=0x6a up_ms=1234

→ info
← info board=IncV3 sensor=ISM330DLC spi=mode3 uart=115200 build=2026-06-17
← end info

→ get xl.odr
← val xl.odr=0 unit=Hz

→ set xl.odr 104
← ok xl.odr=104

→ set g.odr 104
← ok g.odr=104

→ get xl.fs
← val xl.fs=2 unit=g

→ stream on 10
← ok stream=on hz=10
← tel ms=1520 xl_mg=12,-8,994 g_mdps=45,-23,11 temp_c=24.5 st=0x01
← tel ms=1620 xl_mg=11,-9,995 g_mdps=44,-22,10 temp_c=24.5 st=0x01
← tel ms=1720 xl_mg=13,-7,993 g_mdps=46,-21,12 temp_c=24.6 st=0x01

→ stream off
← ok stream=off

→ selftest xl
← ok selftest xl pass dx_mg=85 dy_mg=91 dz_mg=78

→ reg get 0x0F
← reg 0x0F=0x6A name=WHO_AM_I

→ dump
← reg 0x00=0x00 name=FUNC_CFG_ACCESS rst=0x00
← reg 0x04=0x00 name=SENSOR_SYNC_TIME_FRAME rst=0x00
← reg 0x06=0x00 name=FIFO_CTRL1 rst=0x00 chg=0
← reg 0x0D=0x00 name=INT1_CTRL rst=0x00
← reg 0x0F=0x6A name=WHO_AM_I rst=0x6A
← reg 0x10=0x40 name=CTRL1_XL rst=0x00 chg=1
← reg 0x11=0x40 name=CTRL2_G rst=0x00 chg=1
← ... (93 registers total)
← end dump

→ save
← ok save

→ /selftest xl
← ok selftest xl pass dx_mg=85 dy_mg=91 dz_mg=78

→ set tap.en 1
← ok tap.en=1

→ set int1.tap 1
← ok int1.tap=1
← evt tap kind=single ms=4821
← evt tap kind=double ms=5103

→ set tap.en 0
← ok tap.en=0

→ reset
← ok reset
```

---

## Implementation Notes

- **One response per command.** Commands that produce multi-line output (e.g. `info`, `caps`,
  `dump`) always end with an `end <verb>` sentinel.
- **Streaming.** After `ok stream=on`, the device emits `tel` lines at the requested rate until
  `stream off` is received. The CLI must be non-blocking on RX to interleave commands.
- **Async events.** `evt` lines may appear at any point while an interrupt source is active
  (independent of stream state). CLI parsers must handle them at any position in the input stream.
- **Unknown verbs.** The device always replies `err unknown verb=<v>` — never silently ignores.
- **Transport.** Default: TCP `10.11.12.19:20003` (CANET200 RS485 bridge). USB-serial planned.
- **Encoding.** All values ASCII; no binary framing; no length prefix. Floats use `%g` formatting
  (no trailing zeros). Integers decimal unless noted (register addrs/values are `0xNN` hex).
