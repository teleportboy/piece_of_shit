# incctl — IncV3 interactive bench CLI

A Rust/ratatui terminal client (Claude-Code-style: output pane + input line with a `/`
command palette) for the IncV3 board (LPC824 + ISM330DLC). Talks the text line-protocol
in `../newinc/docs/PROTOCOL.md` over a USR-CANET200 (RS485↔TCP) bridge, or USB-serial later.

## Build
```bash
cargo build --release      # -> target/release/incctl  (single static binary)
cargo test                 # 67 unit tests (proto parser, transport, catalog, state, views, ui)
```

## Run the TUI
```bash
./target/release/incctl --tcp 10.11.12.19:20003        # via CANET200 (RS485 @ 115200 8N1)
# ./target/release/incctl --serial /dev/ttyUSB0 115200 # via USB adapter (stub for now)
```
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
src/main.rs        args + headless --probe + launches the TUI
src/app.rs         crossterm event loop (keys -> command -> transport; rx -> parse -> state -> redraw)
src/proto.rs       Msg enum + parse_line + encoders (the wire contract)
src/transport/     Transport trait; tcp.rs (CANET200), serial.rs (USB stub), MockTransport (tests)
src/catalog.rs     named command table + resolve(/cmd -> primitives) + palette filter + presets
src/state.rs       AppState + apply(Msg)
src/views.rs       colored formatters (accel/gyro/temp/angles/imu/regs), atan2 angles, CSV record
src/ui/{mod,theme} ratatui 3-zone layout + palette/ghost helpers + color theme
```
