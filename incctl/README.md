# incctl — IncV3 interactive bench CLI

A Rust/ratatui terminal client (Claude-Code-style: output pane + input line with a `/`
command palette) for the IncV3 board (LPC824 + ISM330DLC). Two backends:
- **text** (default) — the line-protocol in `../newinc/docs/PROTOCOL.md`;
- **modbus** — the incv3 Modbus binary protocol (`shared/uart/modbussimple.cpp`),
  for talking to the angle firmware (APP) and the bootloader (BOOT).
Both run over a USR-CANET200 (RS485↔TCP) bridge or USB-serial @ 115200 8N1.

## Build
```bash
cargo build --release      # -> target/release/incctl  (single static binary)
cargo test                 # unit tests (proto/modbus codec, transport, catalog, state, views, ui)
```
Serial support is on by default (the `serial` feature, `serialport` crate built
without `libudev` port-enumeration). To drop the serial dep entirely:
`cargo build --release --no-default-features`.

## Run the TUI (text protocol — default)
```bash
./target/release/incctl --tcp 10.11.12.19:20003        # via CANET200 (RS485 @ 115200 8N1)
./target/release/incctl --serial /dev/ttyUSB0 115200   # via USB adapter
```

## Run the incv3 Modbus backend
```bash
# live dashboard: auto-detects BOOT vs APP, then polls angles / raw G / temp / version / UUID / status
./target/release/incctl --proto modbus --id 33 --tcp 10.11.12.19:20003

# headless one-shot: detect personality + print one poll, then exit
./target/release/incctl --proto modbus --id 33 --tcp 10.11.12.19:20003 --detect

# headless firmware update: push a new app image to the bootloader, then START_APP
./target/release/incctl --proto modbus --id 1 --tcp 10.11.12.19:20003 --flash incv3_app.bin
```
- `--proto text|modbus` selects the backend (default `text`).
- `--id N` is the Modbus device id: **33** = Tower, **55** = Platform, **243** = weak
  broadcast (the default; any single device on the bus answers — good for first contact).
- **Detect:** reads APP version reg `0x04` (== `0xdbb2` → APP) then BOOT version `0x1004`
  (== `0xb46d` → BOOT).
- **APP poll:** angles `0x05..0x07` (0.01°) + `0x09..0x0B` (whole °), temp `0x08`,
  raw G `0x0E..0x11`, version `0x04`, UUID `0x26..0x35`, hwver `0x37`.
- **BOOT poll:** version `0x1004`, programming status `0x1A01`, UUID `0x1800..`.
  Press **h** to *hold* in the bootloader (writes `0x1005`, disabling the loader timeout).
- TUI keys: **q**/Esc quit, **d** re-detect, **h** hold (BOOT only).

### Firmware update over Modbus (`--flash`)
With the device **held in the bootloader** (BOOT mode), `--flash <path.bin>` pushes a
new application image over RS485 — no JTAG needed:
```bash
./target/release/incctl --proto modbus --id 1 --tcp 10.11.12.19:20003 --flash incv3_app.bin
```
The sequence (`ModbusClient::flash_app`) is:
1. **unlock** — write `0x1A30=0x4B65` then `0x1A31=0x726E`;
2. **set size** — write `0x1F00=<image size>` (this triggers a full erase of the app region);
3. **stream** — write the image in ≤250-byte FC `0x10` chunks to `0x2000+offset`, where
   *offset* is a **register** index (`byte_offset/2`); one register = two image bytes,
   big-endian; an odd trailing byte is padded with `0xFF` (the flash-erased value);
4. **poll** — read status `0x1A01` until `WRITE_FIRST` (bit 5) is set **and** `ERROR`
   (bit 7) is clear (an `ERROR` bit aborts immediately);
5. **start** — write `0x1A33=1` to jump to the freshly written application.

Half-duplex settle (~45 ms) is honored between every request. The command refuses to run
unless `detect()` reports **BOOT** (it will not flash an app that is already running, nor an
unreachable device). On blank config the bootloader answers at id **1**.

### Modbus framing (per `modbussimple.cpp` + `armuart.cpp`)
- CRC16 Modbus RTU (init `0xFFFF`, poly `0xA001`, reflected); stored lo-then-hi in the frame.
- Requests are raw bytes — **no** escaping (the device escapes incoming `0x72` on its own RX).
- Responses escape **only** `0x72` as `0x72 0x72`; incctl un-escapes and frames **by length**
  (robust across the TCP bridge, where inter-frame silence is unreliable).
- Half-duplex: one request → wait for the reply → ~45 ms settle → next (see `SETTLE_MS`).
- Type `/` to open the command palette (filter as you type; command left, description right,
  grey ghost-text for args). Enter sends; the output pane shows parsed responses + live stream.
- Named commands map to firmware primitives: `/accel /gyro /temp /angles /imu /rate /range
  /grange /filter /power /zero /wake /tap /freefall /tilt /orient /fifo /regs /reg /info /reset
  /save /preset …` (see `../newinc/docs/PROTOCOL.md` for the full catalog).

## Headless probe (scriptable validation)
```bash
./target/release/incctl --tcp 10.11.12.19:20003 --probe 'ping; get xl.odr; set xl.odr 416; reg get 0x0f; read'
```
Sends each `;`-separated raw command **paced** (one at a time, reading the response before the
next — required on half-duplex), and prints the parsed `Msg` for each line. Uses the real
transport + parser, so it doubles as an end-to-end hardware test. See
`../newinc/docs/sample_bench_session.txt`.

## ⚠️ RS485 operating notes (learned on hardware)
- **Half-duplex = strict request/response.** Send one command, wait for its reply, then the
  next. Firing several at once makes the host's next command collide with the device's reply
  on the shared bus → garbage. The TUI is naturally paced (one command per Enter); the probe
  paces explicitly.
- **Idle-line noise.** The A/B pair has no fail-safe bias, so between transmissions the bus
  floats and the receiver picks up junk bytes. This is handled in software, not hardware:
  - device side: RX ISR keeps only ASCII command chars; each response line is bracketed with
    leading+trailing CRLF so noise lands on its own discarded line.
  - host side: `write_line` prepends `\n` (flushes residue before each command); the parser
    turns any unrecognized line into an ignored `Log`.
  For a pristine channel, add fail-safe bias resistors on A/B or enable bias on the CANET200.

## Layout
```
src/main.rs        args (--proto/--id) + headless --probe/--detect/--flash + launches the TUI
src/app.rs         text-backend crossterm loop (keys -> command -> transport; rx -> parse -> state)
src/proto.rs       text Msg enum + parse_line + encoders (the text wire contract)
src/modbus.rs      incv3 Modbus codec: crc16 / encode_read / encode_write_multi / Decoder / regs_from_read
src/modbus_app.rs  Modbus register map (APP/BOOT consts) + half-duplex ModbusClient + detect/poll + flash_app
src/modbus_runner.rs  Modbus backend: headless run_detect/run_flash + live TUI (incv3 panel)
src/transport/     Transport trait (text lines + raw bytes); tcp.rs, serial.rs, MockTransport (tests)
src/catalog.rs     named command table + resolve(/cmd -> primitives) + palette filter + presets
src/state.rs       AppState + apply(Msg)
src/views.rs       colored formatters (accel/gyro/temp/angles/imu/regs/incv3), atan2 angles, CSV record
src/ui/{mod,theme} ratatui 3-zone layout + palette/ghost helpers + color theme
```
