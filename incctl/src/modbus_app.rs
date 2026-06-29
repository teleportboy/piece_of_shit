// modbus_app.rs — incv3 Modbus backend: register map, half-duplex client,
// device-mode detect (BOOT vs APP), and the live poll snapshot the TUI renders.
//
// Constants come straight from the firmware headers:
//   app/src/modbusangleconsts.h   (enum RsRegisters, RsConstants)
//   boot/src/modbusconstant.h     (MBADDR_* boot/flash registers)

#![allow(dead_code)]

use crate::modbus::{self, Decoder, ModbusError};
use crate::transport::Transport;
use anyhow::{anyhow, Result};
use std::time::{Duration, Instant};

// ── device ids / magics ─────────────────────────────────────────────────────────
pub const DEV_BROADCAST_WEAK: u8 = 243; // RsConstBroadcatWeak — weak broadcast
pub const DEV_TOWER: u8 = 33; // RsConstTowerDev
pub const DEV_PLATFORM: u8 = 55; // RsConstPlatformDev

// ── APP registers (enum RsRegisters) ────────────────────────────────────────────
pub const APP_REG_VERSION: u16 = 0x04; // == 0xdbb2 -> APP
pub const APP_VERSION_MAGIC: u16 = 0xdbb2; // RsConstAngleVersion
pub const APP_REG_ANGLE001_X: u16 = 0x05; // angle X in 0.01°
pub const APP_REG_ANGLE001_Y: u16 = 0x06;
pub const APP_REG_ANGLE001_Z: u16 = 0x07;
pub const APP_REG_TEMPERATURE: u16 = 0x08;
pub const APP_REG_ANGLE_X: u16 = 0x09; // angle X in whole °
pub const APP_REG_ANGLE_Y: u16 = 0x0A;
pub const APP_REG_ANGLE_Z: u16 = 0x0B;
pub const APP_REG_RAW_GX: u16 = 0x0E; // raw Gx
pub const APP_REG_RAW_GY: u16 = 0x0F;
pub const APP_REG_RAW_GZ: u16 = 0x10;
pub const APP_REG_RAW_T: u16 = 0x11;
pub const APP_REG_CONST_G1: u16 = 0x12;
pub const APP_REG_SCALE_G: u16 = 0x13;
pub const APP_REG_ABS_ANGLE_X: u16 = 0x21;
pub const APP_REG_ABS_ANGLE_Y: u16 = 0x22;
pub const APP_REG_ABS_ANGLE_Z: u16 = 0x23;
pub const APP_REG_UUID_BEGIN: u16 = 0x26; // RegUniqIdBegin .. 0x35 (16 words)
pub const APP_UUID_WORDS: u16 = 16;
pub const APP_REG_HWVER: u16 = 0x37;
pub const APP_REG_MAGIC1: u16 = 0x2500; // write 0x23A5 to unlock writes
pub const APP_REG_MAGIC2: u16 = 0x2501; // write 0x853E
pub const APP_MAGIC1_VAL: u16 = 0x23A5; // RsConstMagic1
pub const APP_MAGIC2_VAL: u16 = 0x853E; // RsConstMagic2

// ── BOOT registers (modbusconstant.h) ───────────────────────────────────────────
pub const BOOT_REG_VERSION: u16 = 0x1004; // == 0xb46d -> BOOT
pub const BOOT_VERSION_MAGIC: u16 = 0xb46d; // MB_VERISON_MAGIC
pub const BOOT_REG_BOOTLOADER_ON: u16 = 0x1005; // read/write holds the bootloader, disables timeout
pub const BOOT_REG_UUID_BEGIN: u16 = 0x1800; // MBADDR_PROC_UNIQ_ID .. (UUID bytes)
pub const BOOT_UUID_WORDS: u16 = 8; // 0x1800..0x1810 = 16 bytes = 8 words
pub const BOOT_REG_UUID_XOR: u16 = 0x17FF; // MBADDR_PROC_UNIQ_ID_XOR
pub const BOOT_REG_STATUS: u16 = 0x1A01; // MBADDR_PROGRAMM_STATUS
pub const BOOT_REG_MAGIC1: u16 = 0x1A30; // write 0x4B65 to unlock flash
pub const BOOT_REG_MAGIC2: u16 = 0x1A31; // write 0x726E
pub const BOOT_MAGIC1_VAL: u16 = 0x4B65;
pub const BOOT_MAGIC2_VAL: u16 = 0x726E;
pub const BOOT_REG_SET_SIZE: u16 = 0x1F00; // writing the size triggers erase
pub const BOOT_REG_DATA: u16 = 0x2000; // flash payload (FC 0x10, up to 250 bytes)
pub const BOOT_REG_START_APP: u16 = 0x1A33; // write != 0 starts the application

// Boot status bits (MBADDR_PROGRAMM_STATUS).
pub const BOOT_ST_MAGIC: u16 = 1 << 0;
pub const BOOT_ST_ERASE: u16 = 1 << 1;
pub const BOOT_ST_WRITE_FIRST: u16 = 1 << 5;
pub const BOOT_ST_ALL_LOADED: u16 = 1 << 6;
pub const BOOT_ST_ERROR: u16 = 1 << 7;

/// Detected device personality.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum DeviceMode {
    Unknown,
    Boot,
    App,
}

impl DeviceMode {
    pub fn label(&self) -> &'static str {
        match self {
            DeviceMode::Unknown => "—",
            DeviceMode::Boot => "BOOT",
            DeviceMode::App => "APP",
        }
    }
}

/// Snapshot of the latest Modbus reads, rendered live by the TUI.
#[derive(Debug, Clone, Default)]
pub struct ModbusState {
    pub mode: DeviceMode,
    pub connected: bool,
    pub dev_id: u8,
    /// Firmware version word (0xdbb2 in APP, 0xb46d in BOOT).
    pub version: Option<u16>,
    pub hwver: Option<u16>,
    /// Angles in 0.01° units (raw register values), X/Y/Z.
    pub angle001: Option<[i16; 3]>,
    /// Angles in whole degrees, X/Y/Z.
    pub angle_deg: Option<[i16; 3]>,
    /// Temperature register (0x08); raw word — interpreted as signed °C-ish.
    pub temp: Option<i16>,
    /// Raw G + T: Gx, Gy, Gz, T (registers 0x0E..0x11).
    pub raw_g: Option<[i16; 4]>,
    /// UUID words (length depends on mode: 16 in APP, 8 in BOOT).
    pub uuid: Vec<u16>,
    /// Boot programming status word (0x1A01).
    pub boot_status: Option<u16>,
    /// Last error / note surfaced for the user.
    pub last_note: Option<String>,
    /// Number of successful poll cycles since connect (liveness).
    pub polls: u64,
}

impl Default for DeviceMode {
    fn default() -> Self {
        DeviceMode::Unknown
    }
}

impl ModbusState {
    pub fn new() -> Self {
        Self::default()
    }

    /// Angles in degrees as floats, from the 0.01° registers (preferred precision).
    pub fn angles_deg_f(&self) -> Option<[f32; 3]> {
        self.angle001
            .map(|[x, y, z]| [x as f32 / 100.0, y as f32 / 100.0, z as f32 / 100.0])
    }
}

/// Quiet gap (ms) required on the half-duplex bus before the next request.
pub const SETTLE_MS: u64 = 45;
/// How long to wait for a response before declaring it lost.
const RESP_TIMEOUT_MS: u64 = 250;

/// Max image bytes per flash data write (FC 0x10 into 0x2000). The device
/// accepts ≤250 bytes per chunk; keep it even (whole 16-bit registers) so the
/// register layout stays aligned. 250 -> 125 registers per write.
pub const FLASH_CHUNK_BYTES: usize = 250;
/// How long to wait for the bootloader to finish erasing + accept the first
/// write before giving up (erase of the whole app region is slow).
const FLASH_STATUS_TIMEOUT_MS: u64 = 8_000;

/// Synchronous half-duplex Modbus client: one request → wait for reply → settle.
/// Wraps a byte-framed [`Transport`]. Used both headlessly and by the TUI loop.
pub struct ModbusClient<'a> {
    tx: &'a mut dyn Transport,
    id: u8,
    dec: Decoder,
}

impl<'a> ModbusClient<'a> {
    pub fn new(tx: &'a mut dyn Transport, id: u8) -> Self {
        Self { tx, id, dec: Decoder::new() }
    }

    pub fn set_id(&mut self, id: u8) {
        self.id = id;
    }

    /// Drop buffered bytes + decoder state so the next exchange starts clean
    /// (call after connect or a timeout/desync).
    pub fn flush(&mut self) {
        let _ = self.tx.read_bytes();
        self.dec.reset();
    }

    /// One blocking read of `count` holding registers (FC 0x03). Half-duplex:
    /// sends the request, waits for the framed reply (by length), then settles.
    pub fn read_holding(&mut self, start: u16, count: u16) -> Result<Vec<u16>> {
        let frame = modbus::encode_read(self.id, modbus::FC_READ_HOLDING, start, count);
        self.exchange_read(&frame, modbus::FC_READ_HOLDING)
    }

    /// One blocking read of `count` input registers (FC 0x04).
    pub fn read_input(&mut self, start: u16, count: u16) -> Result<Vec<u16>> {
        let frame = modbus::encode_read(self.id, modbus::FC_READ_INPUT, start, count);
        self.exchange_read(&frame, modbus::FC_READ_INPUT)
    }

    /// Convenience: read exactly one holding register.
    pub fn read_reg(&mut self, addr: u16) -> Result<u16> {
        let regs = self.read_holding(addr, 1)?;
        regs.first().copied().ok_or_else(|| anyhow!("empty read at 0x{addr:04X}"))
    }

    /// Write registers (FC 0x10). Waits for the ack frame.
    pub fn write_multi(&mut self, start: u16, vals: &[u16]) -> Result<()> {
        let frame = modbus::encode_write_multi(self.id, start, vals);
        self.exchange_ack(&frame)
    }

    /// Write one register (count=1 via FC 0x10).
    pub fn write_reg(&mut self, addr: u16, val: u16) -> Result<()> {
        self.write_multi(addr, &[val])
    }

    /// Flash a new application image over Modbus while the device is held in the
    /// bootloader. Implements the incv3 boot update sequence:
    ///   1. unlock:    write 0x1A30=0x4B65, 0x1A31=0x726E
    ///   2. set size:  write 0x1F00=size  (triggers full erase of the app region)
    ///   3. stream:    write the image in ≤250-byte FC 0x10 chunks to 0x2000+offset
    ///                 (offset is a *register* index = byte_offset/2)
    ///   4. poll:      read 0x1A01 until WRITE_FIRST(bit5) set AND ERROR(bit7) clear
    ///   5. start:     write 0x1A33=1  (jump to the application)
    ///
    /// `image` is the raw `.bin`. An odd-length image is padded with 0xFF (the
    /// flash-erased byte) so the trailing register is whole. Half-duplex settle is
    /// honored by `ModbusClient` between every request.
    pub fn flash_app(&mut self, image: &[u8]) -> Result<()> {
        if image.is_empty() {
            return Err(anyhow!("flash image is empty"));
        }
        if image.len() > 0xFFFF {
            return Err(anyhow!("flash image too large: {} bytes (max 65535)", image.len()));
        }

        // 1. Unlock the flash for writing.
        self.write_reg(BOOT_REG_MAGIC1, BOOT_MAGIC1_VAL)
            .map_err(|e| anyhow!("unlock magic1 (0x{BOOT_REG_MAGIC1:04X}): {e}"))?;
        self.write_reg(BOOT_REG_MAGIC2, BOOT_MAGIC2_VAL)
            .map_err(|e| anyhow!("unlock magic2 (0x{BOOT_REG_MAGIC2:04X}): {e}"))?;

        // 2. Announce the size — this triggers the erase of the application region.
        self.write_reg(BOOT_REG_SET_SIZE, image.len() as u16)
            .map_err(|e| anyhow!("set size (0x{BOOT_REG_SET_SIZE:04X}={}): {e}", image.len()))?;

        // 3. Stream the image in ≤FLASH_CHUNK_BYTES pieces. The data register
        // address is 0x2000 + (byte offset / 2): one register holds two image
        // bytes, big-endian (hi = first byte).
        let mut offset = 0usize;
        while offset < image.len() {
            let end = (offset + FLASH_CHUNK_BYTES).min(image.len());
            let chunk = &image[offset..end];
            let regs = bytes_to_regs(chunk);
            let reg_addr = BOOT_REG_DATA + (offset / 2) as u16;
            self.write_multi(reg_addr, &regs).map_err(|e| {
                anyhow!("flash chunk at byte {offset} (reg 0x{reg_addr:04X}, {} bytes): {e}", chunk.len())
            })?;
            offset = end;
        }

        // 4. Wait for the bootloader to confirm the first write landed and no error.
        self.wait_flash_ready()?;

        // 5. Hand control to the freshly written application.
        self.write_reg(BOOT_REG_START_APP, 1)
            .map_err(|e| anyhow!("start app (0x{BOOT_REG_START_APP:04X}=1): {e}"))?;

        Ok(())
    }

    /// Poll the boot programming status (0x1A01) until WRITE_FIRST is set and
    /// ERROR is clear, or until the timeout. An ERROR bit aborts immediately.
    fn wait_flash_ready(&mut self) -> Result<u16> {
        let deadline = Instant::now() + Duration::from_millis(FLASH_STATUS_TIMEOUT_MS);
        loop {
            let s = self
                .read_reg(BOOT_REG_STATUS)
                .map_err(|e| anyhow!("read status (0x{BOOT_REG_STATUS:04X}): {e}"))?;
            if s & BOOT_ST_ERROR != 0 {
                return Err(anyhow!(
                    "bootloader reported ERROR: status {}",
                    boot_status_flags(s)
                ));
            }
            if s & BOOT_ST_WRITE_FIRST != 0 {
                return Ok(s);
            }
            if Instant::now() >= deadline {
                return Err(anyhow!(
                    "flash status timeout: WRITE_FIRST never set (last status {})",
                    boot_status_flags(s)
                ));
            }
            std::thread::sleep(Duration::from_millis(SETTLE_MS));
        }
    }

    // ── internals ──────────────────────────────────────────────────────────────

    fn send(&mut self, frame: &[u8]) -> Result<()> {
        self.dec.reset();
        let _ = self.tx.read_bytes(); // drop pre-request idle/noise bytes
        self.tx.write_bytes(frame)
    }

    fn settle(&self) {
        std::thread::sleep(Duration::from_millis(SETTLE_MS));
    }

    fn exchange_read(&mut self, frame: &[u8], func: u8) -> Result<Vec<u16>> {
        self.send(frame)?;
        let r = self.await_frame(func);
        self.settle();
        let f = r?;
        Ok(modbus::regs_from_read(&f.data))
    }

    fn exchange_ack(&mut self, frame: &[u8]) -> Result<()> {
        self.send(frame)?;
        let r = self.await_frame(modbus::FC_WRITE_MULTI);
        self.settle();
        r.map(|_| ())
    }

    /// Pump bytes from the transport into the decoder until a full frame of
    /// `func` decodes, or the response times out.
    fn await_frame(&mut self, func: u8) -> Result<modbus::Frame> {
        let deadline = Instant::now() + Duration::from_millis(RESP_TIMEOUT_MS);
        loop {
            let chunk = self.tx.read_bytes()?;
            if !chunk.is_empty() {
                self.dec.push(&chunk);
            }
            match self.dec.try_take(func) {
                Some(Ok(f)) => return Ok(f),
                Some(Err(ModbusError::Exception { func, code })) => {
                    return Err(anyhow!("modbus exception func=0x{func:02X} code=0x{code:02X}"));
                }
                Some(Err(e)) => return Err(anyhow!("{e}")),
                None => {
                    if Instant::now() >= deadline {
                        return Err(anyhow!("modbus read timeout (no reply)"));
                    }
                    std::thread::sleep(Duration::from_millis(2));
                }
            }
        }
    }
}

/// Probe device personality: read APP version (0x04) then BOOT version (0x1004).
/// Returns the detected mode plus the version word that matched.
pub fn detect(cli: &mut ModbusClient) -> DeviceMode {
    if let Ok(v) = cli.read_reg(APP_REG_VERSION) {
        if v == APP_VERSION_MAGIC {
            return DeviceMode::App;
        }
    }
    if let Ok(v) = cli.read_reg(BOOT_REG_VERSION) {
        if v == BOOT_VERSION_MAGIC {
            return DeviceMode::Boot;
        }
    }
    DeviceMode::Unknown
}

/// One APP poll round: angles (0.01° + whole °), temp, raw G, version, UUID.
/// Updates `st` in place; on any read error leaves the prior value and notes it.
pub fn poll_app(cli: &mut ModbusClient, st: &mut ModbusState) {
    // Angles in 0.01° (X/Y/Z contiguous 0x05..0x07).
    match cli.read_holding(APP_REG_ANGLE001_X, 3) {
        Ok(r) if r.len() == 3 => {
            st.angle001 = Some([r[0] as i16, r[1] as i16, r[2] as i16]);
        }
        Ok(_) => {}
        Err(e) => st.last_note = Some(format!("angle001: {e}")),
    }
    // Whole-degree angles (0x09..0x0B) + temp (0x08) in one block 0x08..0x0B.
    match cli.read_holding(APP_REG_TEMPERATURE, 4) {
        Ok(r) if r.len() == 4 => {
            st.temp = Some(r[0] as i16);
            st.angle_deg = Some([r[1] as i16, r[2] as i16, r[3] as i16]);
        }
        Ok(_) => {}
        Err(e) => st.last_note = Some(format!("temp/deg: {e}")),
    }
    // Raw G + T (0x0E..0x11).
    match cli.read_holding(APP_REG_RAW_GX, 4) {
        Ok(r) if r.len() == 4 => {
            st.raw_g = Some([r[0] as i16, r[1] as i16, r[2] as i16, r[3] as i16]);
        }
        Ok(_) => {}
        Err(e) => st.last_note = Some(format!("raw g: {e}")),
    }
    // Version (cheap liveness re-read).
    if let Ok(v) = cli.read_reg(APP_REG_VERSION) {
        st.version = Some(v);
    }
    // UUID (16 words) — slow-ish, but small; refresh each round is fine.
    if let Ok(u) = cli.read_holding(APP_REG_UUID_BEGIN, APP_UUID_WORDS) {
        if !u.is_empty() {
            st.uuid = u;
        }
    }
    if let Ok(hw) = cli.read_reg(APP_REG_HWVER) {
        st.hwver = Some(hw);
    }
    st.polls += 1;
}

/// One BOOT poll round: version, status (0x1A01), UUID (0x1800..).
pub fn poll_boot(cli: &mut ModbusClient, st: &mut ModbusState) {
    if let Ok(v) = cli.read_reg(BOOT_REG_VERSION) {
        st.version = Some(v);
    }
    match cli.read_reg(BOOT_REG_STATUS) {
        Ok(s) => st.boot_status = Some(s),
        Err(e) => st.last_note = Some(format!("status: {e}")),
    }
    if let Ok(u) = cli.read_holding(BOOT_REG_UUID_BEGIN, BOOT_UUID_WORDS) {
        if !u.is_empty() {
            st.uuid = u;
        }
    }
    st.polls += 1;
}

/// "hold in bootloader": read/write of 0x1005 disables the loader timeout.
/// Writing keeps it asserted; we write 1.
pub fn boot_hold(cli: &mut ModbusClient) -> Result<()> {
    cli.write_reg(BOOT_REG_BOOTLOADER_ON, 1)
}

/// Pack image bytes into big-endian 16-bit registers for a flash data write.
/// `hi` byte is the earlier image byte. An odd trailing byte is padded with
/// 0xFF (the flash-erased value) so the last register is whole.
pub fn bytes_to_regs(bytes: &[u8]) -> Vec<u16> {
    let mut regs = Vec::with_capacity(bytes.len().div_ceil(2));
    let mut it = bytes.chunks_exact(2);
    for c in it.by_ref() {
        regs.push(((c[0] as u16) << 8) | c[1] as u16);
    }
    let rem = it.remainder();
    if let [b] = rem {
        regs.push(((*b as u16) << 8) | 0x00FF);
    }
    regs
}

/// Render the UUID words as a hex string (big-endian words, no separators).
pub fn uuid_hex(uuid: &[u16]) -> String {
    if uuid.is_empty() {
        return "—".to_string();
    }
    uuid.iter().map(|w| format!("{w:04X}")).collect::<Vec<_>>().join(" ")
}

/// Decode the boot status word into a short human flag list.
pub fn boot_status_flags(s: u16) -> String {
    let mut f = Vec::new();
    if s & BOOT_ST_MAGIC != 0 {
        f.push("magic");
    }
    if s & BOOT_ST_ERASE != 0 {
        f.push("erase");
    }
    if s & BOOT_ST_WRITE_FIRST != 0 {
        f.push("write_first");
    }
    if s & BOOT_ST_ALL_LOADED != 0 {
        f.push("all_loaded");
    }
    if s & BOOT_ST_ERROR != 0 {
        f.push("ERROR");
    }
    if f.is_empty() {
        format!("0x{s:04X}")
    } else {
        format!("0x{s:04X} [{}]", f.join(","))
    }
}

// ── tests ─────────────────────────────────────────────────────────────────────

#[cfg(test)]
mod tests {
    use super::*;
    use crate::modbus::crc16;
    use crate::transport::MockTransport;

    /// Build a logical FC03 read response and return the on-wire (escaped) bytes.
    fn fc03_response(id: u8, regs: &[u16]) -> Vec<u8> {
        let mut logical = vec![id, modbus::FC_READ_HOLDING, (regs.len() * 2) as u8];
        for &r in regs {
            logical.push((r >> 8) as u8);
            logical.push((r & 0xff) as u8);
        }
        let c = crc16(&logical);
        logical.push((c & 0xff) as u8);
        logical.push((c >> 8) as u8);
        // escape 0x72 -> 0x72 0x72
        let mut wire = Vec::new();
        for b in logical {
            if b == 0x72 {
                wire.push(0x72);
            }
            wire.push(b);
        }
        wire
    }

    fn fc10_ack(id: u8, start: u16, count: u16) -> Vec<u8> {
        let mut logical = vec![
            id,
            modbus::FC_WRITE_MULTI,
            (start >> 8) as u8,
            (start & 0xff) as u8,
            (count >> 8) as u8,
            (count & 0xff) as u8,
        ];
        let c = crc16(&logical);
        logical.push((c & 0xff) as u8);
        logical.push((c >> 8) as u8);
        logical
    }

    #[test]
    fn read_reg_decodes_value() {
        let mut m = MockTransport::new(vec![]);
        m.feed_bytes(&fc03_response(0x01, &[0xDBB2]));
        let mut cli = ModbusClient::new(&mut m, 0x01);
        assert_eq!(cli.read_reg(APP_REG_VERSION).unwrap(), 0xDBB2);
    }

    #[test]
    fn read_reg_request_layout() {
        let mut m = MockTransport::new(vec![]);
        m.feed_bytes(&fc03_response(0x21, &[0x0001]));
        let mut cli = ModbusClient::new(&mut m, 0x21);
        let _ = cli.read_reg(0x0004).unwrap();
        // first (and only) frame written: [id][func][hi][lo][cnt_hi][cnt_lo][crc..]
        let sent = m.sent_bytes();
        assert_eq!(sent.len(), 1);
        assert_eq!(&sent[0][..6], &[0x21, 0x03, 0x00, 0x04, 0x00, 0x01]);
    }

    #[test]
    fn detect_app_from_version_reg() {
        let mut m = MockTransport::new(vec![]);
        m.feed_bytes(&fc03_response(0x21, &[APP_VERSION_MAGIC]));
        let mut cli = ModbusClient::new(&mut m, 0x21);
        assert_eq!(detect(&mut cli), DeviceMode::App);
    }

    #[test]
    fn detect_boot_when_app_version_not_magic() {
        // APP version read returns a non-magic word; then the BOOT (0x1004) read
        // returns the boot magic -> detected as BOOT.
        let mut m = MockTransport::new(vec![]);
        m.feed_bytes(&fc03_response(0x21, &[0x0000])); // reply to APP read (not magic)
        m.feed_bytes(&fc03_response(0x21, &[BOOT_VERSION_MAGIC])); // reply to BOOT read
        let mut cli = ModbusClient::new(&mut m, 0x21);
        assert_eq!(detect(&mut cli), DeviceMode::Boot);
    }

    #[test]
    fn poll_app_fills_angles_and_temp() {
        let mut m = MockTransport::new(vec![]);
        // order of reads in poll_app:
        //  1) angle001 X/Y/Z (3) at 0x05
        //  2) temp+deg (4) at 0x08  -> [temp, degX, degY, degZ]
        //  3) raw g (4) at 0x0E
        //  4) version (1) at 0x04
        //  5) uuid (16) at 0x26
        //  6) hwver (1) at 0x37
        m.feed_bytes(&fc03_response(0x21, &[100, 200, 300])); // 1.00, 2.00, 3.00 deg
        m.feed_bytes(&fc03_response(0x21, &[25, 1, 2, 3])); // temp=25, deg 1/2/3
        m.feed_bytes(&fc03_response(0x21, &[10, 20, 30, 40])); // raw g
        m.feed_bytes(&fc03_response(0x21, &[APP_VERSION_MAGIC]));
        m.feed_bytes(&fc03_response(0x21, &[1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16]));
        m.feed_bytes(&fc03_response(0x21, &[0x0007]));
        let mut cli = ModbusClient::new(&mut m, 0x21);
        let mut st = ModbusState::new();
        poll_app(&mut cli, &mut st);
        assert_eq!(st.angle001, Some([100, 200, 300]));
        assert_eq!(st.angles_deg_f(), Some([1.0, 2.0, 3.0]));
        assert_eq!(st.temp, Some(25));
        assert_eq!(st.angle_deg, Some([1, 2, 3]));
        assert_eq!(st.raw_g, Some([10, 20, 30, 40]));
        assert_eq!(st.version, Some(APP_VERSION_MAGIC));
        assert_eq!(st.uuid.len(), 16);
        assert_eq!(st.hwver, Some(7));
        assert_eq!(st.polls, 1);
    }

    #[test]
    fn poll_boot_reads_status_and_uuid() {
        let mut m = MockTransport::new(vec![]);
        // order: version(1) @0x1004, status(1) @0x1A01, uuid(8) @0x1800
        m.feed_bytes(&fc03_response(0x21, &[BOOT_VERSION_MAGIC]));
        m.feed_bytes(&fc03_response(0x21, &[BOOT_ST_MAGIC | BOOT_ST_ERASE]));
        m.feed_bytes(&fc03_response(0x21, &[0xAAAA, 0xBBBB, 0xCCCC, 0xDDDD, 1, 2, 3, 4]));
        let mut cli = ModbusClient::new(&mut m, 0x21);
        let mut st = ModbusState::new();
        poll_boot(&mut cli, &mut st);
        assert_eq!(st.version, Some(BOOT_VERSION_MAGIC));
        assert_eq!(st.boot_status, Some(BOOT_ST_MAGIC | BOOT_ST_ERASE));
        assert_eq!(st.uuid.len(), 8);
        assert_eq!(st.uuid[0], 0xAAAA);
    }

    #[test]
    fn boot_hold_writes_bootloader_on() {
        let mut m = MockTransport::new(vec![]);
        m.feed_bytes(&fc10_ack(0x21, BOOT_REG_BOOTLOADER_ON, 1));
        let mut cli = ModbusClient::new(&mut m, 0x21);
        boot_hold(&mut cli).unwrap();
        let sent = m.sent_bytes();
        assert_eq!(sent.len(), 1);
        // [id][0x10][addr_hi][addr_lo][cnt_hi][cnt_lo][bytecount][data_hi][data_lo][crc..]
        assert_eq!(sent[0][1], 0x10);
        assert_eq!(((sent[0][2] as u16) << 8) | sent[0][3] as u16, BOOT_REG_BOOTLOADER_ON);
        assert_eq!(&sent[0][7..9], &[0x00, 0x01]); // value 1
    }

    #[test]
    fn read_timeout_when_no_reply() {
        let mut m = MockTransport::new(vec![]); // no bytes fed
        let mut cli = ModbusClient::new(&mut m, 0x21);
        assert!(cli.read_reg(APP_REG_VERSION).is_err());
    }

    #[test]
    fn boot_status_flag_decode() {
        let s = BOOT_ST_MAGIC | BOOT_ST_ERROR;
        let txt = boot_status_flags(s);
        assert!(txt.contains("magic"));
        assert!(txt.contains("ERROR"));
    }

    #[test]
    fn uuid_hex_format() {
        assert_eq!(uuid_hex(&[0x1234, 0xABCD]), "1234 ABCD");
        assert_eq!(uuid_hex(&[]), "—");
    }

    // ── flash sequence: exact frame bytes (incl. CRC via the real codec) ─────────

    /// Build the expected on-wire bytes of a FC10 single-register write so the
    /// flash-frame tests can compare byte-for-byte without re-deriving CRC by hand.
    fn expect_write_single(id: u8, reg: u16, val: u16) -> Vec<u8> {
        modbus::encode_write_single_via_multi(id, reg, val)
    }

    /// unlock step 1: write 0x1A30 = 0x4B65 (MAGIC1).
    #[test]
    fn flash_frame_unlock_magic1() {
        let f = modbus::encode_write_single_via_multi(0x24, BOOT_REG_MAGIC1, BOOT_MAGIC1_VAL);
        // [id][0x10][0x1A][0x30][0x00][0x01][0x02][0x4B][0x65][crc_lo][crc_hi]
        assert_eq!(&f[..9], &[0x24, 0x10, 0x1A, 0x30, 0x00, 0x01, 0x02, 0x4B, 0x65]);
        let crc = crc16(&f[..9]);
        assert_eq!(f[9], (crc & 0xff) as u8);
        assert_eq!(f[10], (crc >> 8) as u8);
        assert_eq!(f.len(), 11);
    }

    /// unlock step 2: write 0x1A31 = 0x726E (MAGIC2). Note the value's high byte
    /// is 0x72 (DLE) — but requests are NOT escaped, so it stays a single 0x72.
    #[test]
    fn flash_frame_unlock_magic2_has_unescaped_dle() {
        let f = modbus::encode_write_single_via_multi(0x24, BOOT_REG_MAGIC2, BOOT_MAGIC2_VAL);
        assert_eq!(&f[..9], &[0x24, 0x10, 0x1A, 0x31, 0x00, 0x01, 0x02, 0x72, 0x6E]);
        // exactly one 0x72 in the data position (no doubling on TX)
        assert_eq!(f[7], 0x72);
    }

    /// set-size step: write 0x1F00 = size (triggers erase).
    #[test]
    fn flash_frame_set_size() {
        let f = modbus::encode_write_single_via_multi(0x24, BOOT_REG_SET_SIZE, 0x1234);
        assert_eq!(&f[..9], &[0x24, 0x10, 0x1F, 0x00, 0x00, 0x01, 0x02, 0x12, 0x34]);
        let crc = crc16(&f[..9]);
        assert_eq!(f[9], (crc & 0xff) as u8);
        assert_eq!(f[10], (crc >> 8) as u8);
    }

    /// data chunk: FC10 write of 4 image bytes (2 registers) to 0x2000.
    #[test]
    fn flash_frame_data_chunk_at_0x2000() {
        // bytes [0xDE,0xAD,0xBE,0xEF] -> regs [0xDEAD, 0xBEEF]
        let regs = bytes_to_regs(&[0xDE, 0xAD, 0xBE, 0xEF]);
        assert_eq!(regs, vec![0xDEAD, 0xBEEF]);
        let f = modbus::encode_write_multi(0x24, BOOT_REG_DATA, &regs);
        // [id][0x10][0x20][0x00][cnt_hi=0][cnt_lo=2][bc=4][DE AD BE EF][crc..]
        assert_eq!(&f[..7], &[0x24, 0x10, 0x20, 0x00, 0x00, 0x02, 0x04]);
        assert_eq!(&f[7..11], &[0xDE, 0xAD, 0xBE, 0xEF]);
        let crc = crc16(&f[..11]);
        assert_eq!(f[11], (crc & 0xff) as u8);
        assert_eq!(f[12], (crc >> 8) as u8);
        assert_eq!(f.len(), 13);
    }

    /// data chunk address advances by register index (byte_off/2), not byte off.
    #[test]
    fn flash_frame_second_chunk_address() {
        // After a 250-byte first chunk (125 regs), the next write starts at
        // 0x2000 + 125 = 0x207D.
        let off = FLASH_CHUNK_BYTES; // 250
        let reg_addr = BOOT_REG_DATA + (off / 2) as u16;
        assert_eq!(reg_addr, 0x2000 + 125);
        let f = modbus::encode_write_multi(0x24, reg_addr, &[0x0102]);
        assert_eq!(&f[..4], &[0x24, 0x10, 0x20, 0x7D]);
    }

    /// start-app step: write 0x1A33 = 1.
    #[test]
    fn flash_frame_start_app() {
        let f = modbus::encode_write_single_via_multi(0x24, BOOT_REG_START_APP, 1);
        assert_eq!(&f[..9], &[0x24, 0x10, 0x1A, 0x33, 0x00, 0x01, 0x02, 0x00, 0x01]);
        let crc = crc16(&f[..9]);
        assert_eq!(f[9], (crc & 0xff) as u8);
        assert_eq!(f[10], (crc >> 8) as u8);
    }

    /// bytes_to_regs packs big-endian and 0xFF-pads an odd trailing byte.
    #[test]
    fn bytes_to_regs_packing_and_pad() {
        assert_eq!(bytes_to_regs(&[0x12, 0x34]), vec![0x1234]);
        assert_eq!(bytes_to_regs(&[0x12, 0x34, 0xAB]), vec![0x1234, 0xABFF]);
        assert_eq!(bytes_to_regs(&[0xAB]), vec![0xABFF]);
        assert_eq!(bytes_to_regs(&[]), Vec::<u16>::new());
    }

    /// Full flash_app round-trip over MockTransport: assert the exact frames sent,
    /// in order, including the unlock/size/data/start writes and the status poll.
    #[test]
    fn flash_app_full_sequence_frames() {
        let id = 0x24;
        let mut m = MockTransport::new(vec![]);
        // Replies, in request order:
        //  unlock1, unlock2, set_size, data-chunk : FC10 acks
        m.feed_bytes(&fc10_ack(id, BOOT_REG_MAGIC1, 1));
        m.feed_bytes(&fc10_ack(id, BOOT_REG_MAGIC2, 1));
        m.feed_bytes(&fc10_ack(id, BOOT_REG_SET_SIZE, 1));
        m.feed_bytes(&fc10_ack(id, BOOT_REG_DATA, 2)); // 2 regs (4 bytes)
        //  status poll : FC03 read returns WRITE_FIRST set, ERROR clear
        m.feed_bytes(&fc03_response(id, &[BOOT_ST_WRITE_FIRST]));
        //  start_app : FC10 ack
        m.feed_bytes(&fc10_ack(id, BOOT_REG_START_APP, 1));

        let image = [0xDEu8, 0xAD, 0xBE, 0xEF];
        let mut cli = ModbusClient::new(&mut m, id);
        cli.flash_app(&image).unwrap();

        let sent = m.sent_bytes();
        assert_eq!(sent.len(), 6, "unlock1, unlock2, size, data, status-read, start");
        assert_eq!(sent[0], expect_write_single(id, BOOT_REG_MAGIC1, BOOT_MAGIC1_VAL));
        assert_eq!(sent[1], expect_write_single(id, BOOT_REG_MAGIC2, BOOT_MAGIC2_VAL));
        assert_eq!(sent[2], expect_write_single(id, BOOT_REG_SET_SIZE, image.len() as u16));
        assert_eq!(sent[3], modbus::encode_write_multi(id, BOOT_REG_DATA, &[0xDEAD, 0xBEEF]));
        // status poll is a FC03 read of 0x1A01, count 1
        assert_eq!(&sent[4][..6], &[id, modbus::FC_READ_HOLDING, 0x1A, 0x01, 0x00, 0x01]);
        assert_eq!(sent[5], expect_write_single(id, BOOT_REG_START_APP, 1));
    }

    /// A multi-chunk image (>250 bytes) advances the data register address by the
    /// register count of each prior chunk.
    #[test]
    fn flash_app_chunks_large_image() {
        let id = 0x24;
        // 300 bytes -> chunk1 = 250 bytes (125 regs) @0x2000, chunk2 = 50 bytes
        // (25 regs) @0x2000+125.
        let image: Vec<u8> = (0..300u32).map(|i| (i & 0xff) as u8).collect();
        let mut m = MockTransport::new(vec![]);
        m.feed_bytes(&fc10_ack(id, BOOT_REG_MAGIC1, 1));
        m.feed_bytes(&fc10_ack(id, BOOT_REG_MAGIC2, 1));
        m.feed_bytes(&fc10_ack(id, BOOT_REG_SET_SIZE, 1));
        m.feed_bytes(&fc10_ack(id, BOOT_REG_DATA, 125));
        m.feed_bytes(&fc10_ack(id, BOOT_REG_DATA + 125, 25));
        m.feed_bytes(&fc03_response(id, &[BOOT_ST_WRITE_FIRST]));
        m.feed_bytes(&fc10_ack(id, BOOT_REG_START_APP, 1));

        let mut cli = ModbusClient::new(&mut m, id);
        cli.flash_app(&image).unwrap();

        let sent = m.sent_bytes();
        // sent[3] = chunk1 @0x2000, sent[4] = chunk2 @0x207D
        assert_eq!(&sent[3][2..4], &[0x20, 0x00]);
        assert_eq!(&sent[3][4..6], &[0x00, 125]); // 125 regs
        assert_eq!(&sent[4][2..4], &[0x20, 0x7D]); // 0x2000 + 125
        assert_eq!(&sent[4][4..6], &[0x00, 25]); // 25 regs
    }

    /// An odd-length image pads the last register's low byte with 0xFF.
    #[test]
    fn flash_app_odd_length_pads_ff() {
        let id = 0x24;
        let image = [0x11u8, 0x22, 0x33]; // 3 bytes -> regs [0x1122, 0x33FF]
        let mut m = MockTransport::new(vec![]);
        m.feed_bytes(&fc10_ack(id, BOOT_REG_MAGIC1, 1));
        m.feed_bytes(&fc10_ack(id, BOOT_REG_MAGIC2, 1));
        m.feed_bytes(&fc10_ack(id, BOOT_REG_SET_SIZE, 1));
        m.feed_bytes(&fc10_ack(id, BOOT_REG_DATA, 2));
        m.feed_bytes(&fc03_response(id, &[BOOT_ST_WRITE_FIRST]));
        m.feed_bytes(&fc10_ack(id, BOOT_REG_START_APP, 1));

        let mut cli = ModbusClient::new(&mut m, id);
        cli.flash_app(&image).unwrap();
        let sent = m.sent_bytes();
        // set_size carries the *true* image length (3), not the padded one.
        assert_eq!(sent[2], expect_write_single(id, BOOT_REG_SET_SIZE, 3));
        // data frame holds 0x11 0x22 0x33 0xFF
        assert_eq!(&sent[3][7..11], &[0x11, 0x22, 0x33, 0xFF]);
    }

    /// The status poll aborts immediately if the bootloader sets the ERROR bit.
    #[test]
    fn flash_app_aborts_on_error_status() {
        let id = 0x24;
        let image = [0x01u8, 0x02];
        let mut m = MockTransport::new(vec![]);
        m.feed_bytes(&fc10_ack(id, BOOT_REG_MAGIC1, 1));
        m.feed_bytes(&fc10_ack(id, BOOT_REG_MAGIC2, 1));
        m.feed_bytes(&fc10_ack(id, BOOT_REG_SET_SIZE, 1));
        m.feed_bytes(&fc10_ack(id, BOOT_REG_DATA, 1));
        // status read returns ERROR bit set
        m.feed_bytes(&fc03_response(id, &[BOOT_ST_ERROR]));
        let mut cli = ModbusClient::new(&mut m, id);
        let err = cli.flash_app(&image).unwrap_err();
        assert!(err.to_string().contains("ERROR"), "got: {err}");
        // START_APP must NOT have been sent (only 5 frames: 4 writes + 1 status read)
        assert_eq!(m.sent_bytes().len(), 5);
    }

    /// Empty image is rejected before any wire traffic.
    #[test]
    fn flash_app_rejects_empty_image() {
        let mut m = MockTransport::new(vec![]);
        let mut cli = ModbusClient::new(&mut m, 0x24);
        assert!(cli.flash_app(&[]).is_err());
        assert_eq!(m.sent_bytes().len(), 0);
    }
}
