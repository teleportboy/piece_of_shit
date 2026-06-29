# IncV3 ISM330DLC Bring-up — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.
> **NOTE:** This repo is NOT under git. Replace every "commit" step with "rebuild + (operator) flash + verify on hardware". The flash/JTAG/CANET loop is driven by the orchestrator (main session), not by code subagents.

**Goal:** Get the incv3 inclinometer fully working on the ISM330DLC board end-to-end: bootloader + application coexist, the application produces **live tilt angles** over Modbus, and `incctl` reads both bootloader and application.

**Architecture:** LPC824 firmware split into bootloader (flash `0x0000`) and application (flash `0x2400`). The two critical SPI driver hangs are **already fixed** (see Phase 0). Remaining work: (1) make the app produce real accelerometer data on a blank config sector, (2) make bootloader hand off to the app reliably, (3) reconcile Modbus addressing, (4) finish `incctl` (firmware-update over Modbus + live validation).

**Tech Stack:** C++11 (no STL/RTTI/exceptions), arm-none-eabi-gcc, CMake, LPC824 LPCOpen HAL; Rust (ratatui/crossterm) for `incctl`; J-Link (flash/JTAG), CANET200 RS485↔TCP bridge (`10.11.12.19:20003`) for Modbus.

## Global Constraints

- MCU: `LPC824M201` (Cortex-M0+, 32 KB flash, 8 KB RAM). Flash map: boot `0x0000–0x23FF` (≤9216 B), app `0x2400–0x7BFF` (≤23040 B), config sector 31 `0x7C00–0x7FFF`.
- Build: `cd incv3/build && cmake -DCMAKE_TOOLCHAIN_FILE=../arm-none-eabi-lpc824.cmake -DCMAKE_BUILD_TYPE=Release .. && make -jN`. Relink after `.ld` change requires `rm -f app/incv3_app app/incv3_app.bin` first (CMake does not track linker scripts).
- App build flags: `-O2`, `-fno-rtti -fno-exceptions -fno-threadsafe-statics`, `IN_ANGLE485` defined. Compiler **caches non-volatile members in busy-wait loops** — any variable shared with an ISR and polled in a `while` must be `volatile`.
- Modbus framing (incv3): CRC16 `0xA001`/init `0xFFFF`/LSB-first; request = raw bytes (no escaping); device escapes `0x72`→`0x72 0x72` on its TX; parse responses by length. Verified against the live bootloader.
- Device Modbus IDs observed on blank config: bootloader = `1`, application = `36` (`0x24`, = `getXorUUID()&0x7F`). UUID = `38 90 02 15 43 0c 9a af …`.
- Verification transports: J-Link for flash/JTAG; `tools/incv3_probe.py` and `tools/canet_sniff.py` for Modbus over CANET.
- Do NOT change the Modbus register map (`app/src/modbusangleconsts.h`) — the host (BeagleBone) depends on it.

---

## Phase 0 — DONE (context, do not redo)

- **SPI fix #1 (EOT on 1-byte read):** `app/src/adxl/spilpc.cpp::spiHandler()` — `SPI_TXDATCTL_EOT` was set on the command byte when `readLen<=1` (breaks `WHO_AM_I`). Replaced with `isLastByte` logic.
- **SPI fix #2 (volatile):** `app/src/adxl/spilpc.h` — `m_sendLen`/`m_readLen` are now `volatile` (were cached in the `waitForOperation()` busy-wait under `-O2` → infinite hang).
- **Result (verified on HW, standalone app at `0x0000`):** app runs, services Modbus; `reg 0x04 = 0xdbb2`, UUID matches, `WHO_AM_I = 0x6A` (`m_whoAmIErrors = 0` → ISM330 answers on SPI). Both fixes live in the shared driver, so the normal `0x2400` build inherits them.
- **Infra working:** `incctl` Modbus-DLE codec (94 tests pass, validated vs live bootloader: read `0x1004=0xb46d`, UUID, status `0x1A01`); J-Link flash (`erase`/`loadbin`/`verifybin`); `tools/incv3_probe.py`, `tools/canet_sniff.py`, `tools/incv3_spam.py`.
- **Known open symptom:** with a blank config sector, `RegRawG* = 0` and angle is static (`Z=9000`). Root-caused as config-driven (Task 1).

---

## Task 1 — App produces real accel data on a blank/invalid config sector  *(agent: firmware; then orchestrator verifies on HW)*

**Why:** On a blank config (`0x7C00` = `0xFF…`), `MemConfig` fields are garbage. `MeasHolder::correctRawG()` multiplies by per-axis anisotropy coefficients and shifts (`(v*coef)>>14`); a garbage/zero coefficient zeroes `RegRawG`. The fix is to detect an invalid config and apply `setDeafult()` (note the existing spelling) with sane ISM330 values, persist it, and reload — so anisotropy is neutral, axes/zero are sane, and addressing becomes deterministic.

**Files:**
- Read first: `app/src/angleconfig.h`, `app/src/angleconfig.cpp` (find `setDeafult()`, `saveConfig()`, the load path, and the validity/magic/version check), `app/src/measholder.cpp` (`correctRawG()` anisotropy formula), `app/src/mainAngle2.cpp:408-433` (address + startup), `app/src/modbusangleconsts.h` (`RsConstMagic1=0x23A5`, `RsConstMagic2=0x853E`, `RsConstAngleVersion=0xdbb2`).
- Modify: `app/src/angleconfig.cpp` (and `.h` if a helper is added). Possibly `app/src/mainAngle2.cpp` (call the validity-check/setDefault on startup before `adxlReset()`).

**Interfaces:**
- Consumes: `MemConfig* AngleConfig::instance()->currentConfig()`, `AngleConfig::saveConfig(magic1,magic2)`, `MemConfig::setDeafult()`.
- Produces: a startup-time guarantee that `currentConfig()` holds valid values whenever the flash config is blank/invalid; default Modbus address is deterministic and equal to the bootloader's default (see Task 2 for the agreed value).

- [ ] **Step 1: Read `angleconfig.cpp`/`.h` and `measholder.cpp`.** Confirm: (a) how config validity is decided on load (magic? version field? checksum?), (b) the exact `setDeafult()` values (anisotropy, axeAffect, scaleForG, sensorFrequency, address-related fields), (c) the anisotropy formula in `correctRawG()` and the "neutral" coefficient value (the one that makes `(v*coef)>>14 == v`). Write findings as a comment block at the top of your change.
- [ ] **Step 2: Add an explicit validity check + auto-default.** In the config load path (or early in `main()` before `adxlReset()`), if the loaded config is invalid (magic/version mismatch, OR anisotropy coefficient == 0/0xFFFF), call `currentConfig()->setDeafult()` and `saveConfig(RsConstMagic1, RsConstMagic2)`, then reload. Ensure `setDeafult()` sets: neutral anisotropy (so `RegRawG` ≠ 0), `axeAffect` to the standard mapping, `scaleForG=2`, `sensorFrequency=104` (nearest valid ISM330 ODR), all `rawZerro*=0`, `mul/div` angle = identity, and the default Modbus address per Task 2.
- [ ] **Step 3: Build.** `cd incv3/build && make incv3_app 2>&1 | tail -20`. Expected: builds, `app.bin` ≤ 23040 B, no new warnings beyond the pre-existing `startupTick`.
- [ ] **Step 4 (orchestrator, HW): standalone verify.** Relink at `0x0000`, flash, `tools/incv3_probe.py app 10.11.12.19 20003 <addr>`. Expected: `RegRawG*` are non-zero and **change when the board is tilted**; `RegAngle001*` track tilt (≈0° flat, grows with tilt). If still zero → fall back to JTAG diagnosis of `adxlDoWork()` data path (orchestrator).
- [ ] **Step 5: Persist as the verified deliverable.** (No git — leave the source change in place; orchestrator records the verified `app.bin`.)

---

## Task 2 — Reconcile bootloader/application default Modbus address  *(agent: firmware)*

**Why:** On blank config the bootloader defaults to address `1` (its `getXorUUID()` fallback is commented out) while the app defaults to `getXorUUID()&0x7F = 36`. A host/`incctl` cannot use one address for both modes. Make them identical.

**Files:**
- Modify: `boot/src/mainboot1.cpp:327-334` (boot address fallback) and/or `app/src/mainAngle2.cpp:408-413` (app address fallback). Cross-check `app/src/mainAngle2.cpp:337-361` (`resetHardwareDefaut`) uses the same logic.

**Interfaces:**
- Consumes: `Flasher::getFirstConfigInt()` / `Uuid::instance()->getFirstConfigInt()`, `getXorUUID()`.
- Produces: identical default-address computation in boot and app. Chosen rule (pick ONE and use verbatim in both): **`addr = getFirstConfigInt()&0x7F; if(addr==0||addr==0x7F){ addr = getXorUUID()&0x7F; if(addr==0||addr==0x7F) addr=1; }`** — i.e. enable the bootloader's commented XorUUID branch so boot matches the app. (After Task 1 persists a config, both will instead read the saved address; this only governs the very-first blank boot.)

- [ ] **Step 1:** Edit `boot/src/mainboot1.cpp` to enable the `getXorUUID()&0x7F` fallback branch (currently commented at lines ~331-332), making it identical to the app's logic.
- [ ] **Step 2:** Confirm `app/src/mainAngle2.cpp` already uses that exact rule; if not, align it.
- [ ] **Step 3: Build both.** `make incv3_boot incv3_app`. Expected: boot ≤ 9216 B, app ≤ 23040 B.
- [ ] **Step 4 (orchestrator, HW):** flash boot+app; read bootloader `0x1003` and app `0x04` at the same address — both must answer.

---

## Task 3 — Fix bootloader → application hand-off  *(orchestrator-led; HW-in-loop; agent may draft)*

**Why:** On cold boot the bootloader sets the fast-start magic (`0x73678AE4` @ `0x10001F00`) and issues `SCB->AIRCR` reset, expecting the next boot to fast-start and `realStart()` to jump. The magic does **not** survive the software reset (we never observe the `start-` banner; only `Hi.BOOT…%>` loops), so the app never auto-runs. A manual JTAG-written magic + reset DID survive and jumped correctly — so `realStart()` works; the magic persistence across `SCB->AIRCR` is the broken link.

**Files:**
- Investigate/Modify: `boot/src/mainboot1.cpp` (`startApp()` lines 186-212, `realStart()` 128-184, `main()` 394-405), `boot/linker/boot1spur_Release_memory.ld` / `boot/src/cr_startup_lpc82x_boot.cpp` (is `0x10001F00` cleared by ROM/startup?).

**Interfaces:**
- Consumes: shared-RAM symbol `__base_RamShare` (`0x10001F00`), `FastStartupMagicValue` (`shared/wdttool.h`).
- Produces: a bootloader that, after its update-timeout, reliably runs the application.

- [ ] **Step 1 (orchestrator, HW):** Determine why the magic is lost across `SCB->AIRCR`: write magic via JTAG, software-reset (set `AIRCR` via JTAG), halt at `main()` entry, read `0x10001F00`. Identify the clearer (LPC ROM top-of-RAM usage vs startup `.bss`/section init vs write not committed).
- [ ] **Step 2: Apply the minimal robust fix** (choose per Step 1 finding):
  - (a) If ROM/top-of-RAM clobbers it: move the magic to a lower shared-RAM word not used by the ROM.
  - (b) If the write isn't committed before reset: add `__DSB()` + a read-back of `*sharePtr` before `SCB->AIRCR`.
  - (c) If neither is reliable: make `startApp()` jump **directly** (replicate `realStart()`'s `SYSMEMREMAP=2; VTOR=0x2400; __set_MSP; jump`) instead of magic+reset, after `frameWatchdogWaitSafe()`.
- [ ] **Step 3: Build boot.** `make incv3_boot` (≤9216 B).
- [ ] **Step 4 (orchestrator, HW):** flash boot+app, power-cycle/reset; sniff CANET — within the boot timeout the device must stop emitting `Hi.BOOT…%>` and start answering app Modbus (`0x04=0xdbb2`). LED (IR204A, PIO0_0) blinks (verify via camera).

---

## Task 4 — `incctl`: bootloader firmware-update over Modbus  *(agent: Rust)*

**Why:** `incctl`'s Modbus backend reads boot/app registers but leaves the firmware-upload sequence as TODO. Implement it so a new app image can be flashed over RS485 without JTAG.

**Files:**
- Read first: `incctl/src/modbus.rs` (codec), `incctl/src/modbus_app.rs` (register map + `ModbusClient`), `incctl/src/modbus_runner.rs`.
- Modify: `incctl/src/modbus_app.rs` (add update routine), `incctl/src/modbus_runner.rs` (CLI/headless entry), `incctl/README.md`.

**Interfaces:**
- Consumes: `ModbusClient::write_reg/write_multi`, `encode_write_multi`, the boot register constants (`MAGIC1=0x1A30=0x4B65`, `MAGIC2=0x1A31=0x726E`, `SET_SIZE=0x1F00`, `DATA=0x2000`, `START_APP=0x1A33`, `PROGRAMM_STATUS=0x1A01` with `WRITE_FIRST=bit5`, `ERROR=bit7`).
- Produces: `ModbusClient::flash_app(image: &[u8]) -> Result<()>` and a `--flash <path.bin>` headless command.

- [ ] **Step 1: Unit test the frame builders** for the update sequence (unlock writes, `SET_SIZE`, a 250-byte `0x10` data chunk to `0x2000+offset`, `START_APP`) — assert exact bytes incl. CRC, using the codec. Run `cargo test`.
- [ ] **Step 2: Implement `flash_app()`**: unlock (`0x1A30=0x4B65`, `0x1A31=0x726E`) → `0x1F00=size` (triggers erase) → stream image in ≤250-byte writes to `0x2000+off` → poll `0x1A01` until `WRITE_FIRST && !ERROR` → write `0x1A33=1`. Honor 35-45 ms half-duplex settle.
- [ ] **Step 3:** Wire `--flash <path>` in `modbus_runner.rs`; update README.
- [ ] **Step 4: Build/test.** `cd incctl && cargo build && cargo test 2>&1 | tail -20`. Expected: green.
- [ ] **Step 5 (orchestrator, HW):** with the device held in bootloader, `incctl --proto modbus --flash incv3_app.bin --tcp 10.11.12.19:20003`; verify the app boots and answers `0x04=0xdbb2`.

---

## Task 5 — Full integration & end-to-end verification  *(orchestrator; HW)*

**Files:** rebuild `boot/incv3_boot.bin` + `app/incv3_app.bin` (normal `0x2400` linker), `incv3/flash.jlink`.

- [ ] **Step 1:** Ensure `app/linker/incv3_Release_memory.ld` is back to `memFlashStart=0x2400 / memFlashSize=0x5A00`; force-relink both (`rm -f app/incv3_app*`; `make`).
- [ ] **Step 2:** Flash boot@`0x0000` + app@`0x2400` via `flash.jlink`; `verifybin` both.
- [ ] **Step 3:** Power-cycle. Verify in order: bootloader answers `0x1004=0xb46d`; after timeout auto-jumps; app answers `0x04=0xdbb2`; `RegRawG*` live; `RegAngle001*` track physical tilt; IR LED blinks (camera).
- [ ] **Step 4:** `incctl --proto modbus --tcp 10.11.12.19:20003` shows mode (BOOT/APP), angles, raw G, temp, UUID updating live.
- [ ] **Step 5:** Record final binary sizes and the verified register snapshot in this plan's "Results" section.

---

## Out of scope (later)
- Gyroscope fusion (ISM330 `CTRL2_G` stays `0x00`).
- Temperature calibration coefficients for ISM330 (`mulT/divT/offsetT`).
- New-board peripherals: IR204A purpose, TPS3823 watchdog timing, SY6283 power-switch sequencing, `PIO0_4` INT1.
