// modbus.rs — incv3 Modbus codec (framing per shared/uart/modbussimple.cpp + armuart.cpp)
//
// Wire contract (incctl <-> incv3 device over TCP CANET bridge or serial 115200 8N1):
//
// CRC16: init=0xFFFF, poly=0xA001, reflected (LSB-first) — standard Modbus RTU.
//   In the frame the CRC is stored LOW byte first, then HIGH byte (lo, hi).
//
// REQUEST (incctl -> device): raw bytes, NO escaping, NO break markers, then silence.
//   The device escapes the incoming 0x72 on its own RX, so incctl does NOT escape on TX.
//   Read  FC 0x03/0x04: [id][func][addr_hi][addr_lo][cnt_hi][cnt_lo][crc_lo][crc_hi]
//   Write FC 0x10:      [id][func][addr_hi][addr_lo][cnt_hi][cnt_lo][bytecount][data..][crc_lo][crc_hi]
//
// RESPONSE (device -> incctl): on the wire the byte 0x72 (and ONLY 0x72) is escaped as 0x72 0x72.
//   Parse BY LENGTH (more robust than inter-frame silence over a TCP bridge):
//     error  (func & 0x80): [id][func][errcode][crc_lo][crc_hi]                     = 5 logical bytes
//     FC03/04:              [id][func][bytecount][data x bytecount][crc_lo][crc_hi] = 3 + bytecount + 2
//     FC10:                 [id][func][addr_hi][addr_lo][cnt_hi][cnt_lo][crc_lo][crc_hi] = 8
//   Un-escape 0x72 0x72 -> 0x72 first; CRC is verified over the logical bytes minus the last 2.

#![allow(dead_code)]

/// Escape byte (UART_BR_DLE) used by the device's framing layer.
const DLE: u8 = 0x72;

/// Modbus function codes.
pub const FC_READ_HOLDING: u8 = 0x03;
pub const FC_READ_INPUT: u8 = 0x04;
pub const FC_WRITE_MULTI: u8 = 0x10;

/// CRC16 (Modbus): init=0xFFFF, poly=0xA001, reflected / LSB-first.
///
/// Returns the value with low and high bytes *not* swapped (matches the C++
/// `crc16` exactly). When emitting a frame, append `(crc & 0xff)` then `(crc >> 8)`.
pub fn crc16(buf: &[u8]) -> u16 {
    let mut crc: u16 = 0xFFFF;
    for &b in buf {
        crc ^= b as u16;
        for _ in 0..8 {
            if crc & 0x0001 != 0 {
                crc >>= 1;
                crc ^= 0xA001;
            } else {
                crc >>= 1;
            }
        }
    }
    crc
}

/// Append the CRC of `frame` to `frame` as [lo, hi].
fn append_crc(frame: &mut Vec<u8>) {
    let crc = crc16(frame);
    frame.push((crc & 0xff) as u8);
    frame.push((crc >> 8) as u8);
}

/// Encode a read request (FC 0x03 holding or 0x04 input).
/// `[id][func][start_hi][start_lo][count_hi][count_lo][crc_lo][crc_hi]`
pub fn encode_read(id: u8, func: u8, start: u16, count: u16) -> Vec<u8> {
    let mut f = Vec::with_capacity(8);
    f.push(id);
    f.push(func);
    f.push((start >> 8) as u8);
    f.push((start & 0xff) as u8);
    f.push((count >> 8) as u8);
    f.push((count & 0xff) as u8);
    append_crc(&mut f);
    f
}

/// Encode a write-multiple-registers request (FC 0x10).
/// `[id][0x10][start_hi][start_lo][cnt_hi][cnt_lo][bytecount][data..][crc_lo][crc_hi]`
/// `data` is big-endian per register; `bytecount == vals.len()*2`.
pub fn encode_write_multi(id: u8, start: u16, vals: &[u16]) -> Vec<u8> {
    let count = vals.len() as u16;
    let bytecount = (vals.len() * 2) as u8;
    let mut f = Vec::with_capacity(9 + vals.len() * 2);
    f.push(id);
    f.push(FC_WRITE_MULTI);
    f.push((start >> 8) as u8);
    f.push((start & 0xff) as u8);
    f.push((count >> 8) as u8);
    f.push((count & 0xff) as u8);
    f.push(bytecount);
    for &v in vals {
        f.push((v >> 8) as u8);
        f.push((v & 0xff) as u8);
    }
    append_crc(&mut f);
    f
}

/// Encode a single-register write expressed as a FC 0x10 with count=1.
/// (The device speaks FC 0x10; there is no plain FC 0x06 path here.)
pub fn encode_write_single_via_multi(id: u8, reg: u16, val: u16) -> Vec<u8> {
    encode_write_multi(id, reg, &[val])
}

/// A fully decoded, CRC-verified logical frame (CRC stripped).
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Frame {
    pub id: u8,
    pub func: u8,
    /// Function-specific body with bytecount/header stripped:
    ///  - FC03/04: register data bytes (big-endian pairs)
    ///  - FC10:    [start_hi, start_lo, count_hi, count_lo]
    ///  - error:   [errcode]
    pub data: Vec<u8>,
}

/// Errors that can surface while decoding a response frame.
#[derive(Debug, Clone, PartialEq, Eq)]
pub enum ModbusError {
    /// CRC over the logical bytes did not match the trailing [lo, hi].
    BadCrc { expected: u16, got: u16 },
    /// Device returned a Modbus exception (func & 0x80); carries the exception code.
    Exception { func: u8, code: u8 },
    /// The frame's function did not match the function the caller expected.
    UnexpectedFunc { expected: u8, got: u8 },
}

impl std::fmt::Display for ModbusError {
    fn fmt(&self, fmt: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            ModbusError::BadCrc { expected, got } => {
                write!(fmt, "modbus crc mismatch: expected 0x{expected:04X}, got 0x{got:04X}")
            }
            ModbusError::Exception { func, code } => {
                write!(fmt, "modbus exception func=0x{func:02X} code=0x{code:02X}")
            }
            ModbusError::UnexpectedFunc { expected, got } => {
                write!(fmt, "modbus unexpected func: expected 0x{expected:02X}, got 0x{got:02X}")
            }
        }
    }
}

impl std::error::Error for ModbusError {}

/// Streaming response decoder. Feed raw wire bytes via [`Decoder::push`] (which
/// un-escapes `0x72 0x72 -> 0x72`), then pull a frame with [`Decoder::try_take`].
#[derive(Debug, Default)]
pub struct Decoder {
    /// Un-escaped logical bytes accumulated so far.
    buf: Vec<u8>,
    /// True while the previous wire byte was a lone 0x72 (awaiting its pair).
    pending_dle: bool,
}

impl Decoder {
    pub fn new() -> Self {
        Self::default()
    }

    /// Number of logical (un-escaped) bytes currently buffered.
    pub fn buffered(&self) -> usize {
        self.buf.len()
    }

    /// Drop all buffered state (e.g. after a timeout / desync).
    pub fn reset(&mut self) {
        self.buf.clear();
        self.pending_dle = false;
    }

    /// Feed raw wire bytes, un-escaping `0x72 0x72 -> 0x72`. A lone trailing
    /// `0x72` is held until its pair arrives in a later `push`.
    pub fn push(&mut self, wire: &[u8]) {
        for &b in wire {
            if self.pending_dle {
                // Previous byte was 0x72. Per the device framing, the only
                // escaped byte is 0x72 itself (0x72 0x72 -> 0x72). A following
                // 0x01 would be a break marker (DLE STP), which requests never
                // carry; treat anything else defensively by emitting the 0x72.
                self.pending_dle = false;
                self.buf.push(DLE);
                if b != DLE {
                    self.buf.push(b);
                }
            } else if b == DLE {
                self.pending_dle = true;
            } else {
                self.buf.push(b);
            }
        }
    }

    /// Compute the total logical length of the frame starting at buf[0], given
    /// the expected function code. Returns `None` if not enough bytes are
    /// buffered yet to even know the length.
    fn frame_len(&self, expected_func: u8) -> Option<usize> {
        if self.buf.len() < 2 {
            return None;
        }
        let func = self.buf[1];
        if func & 0x80 != 0 {
            // error: [id][func][errcode][crc_lo][crc_hi]
            return Some(5);
        }
        match expected_func {
            FC_READ_HOLDING | FC_READ_INPUT => {
                // [id][func][bytecount][data x bytecount][crc_lo][crc_hi]
                if self.buf.len() < 3 {
                    return None;
                }
                Some(3 + self.buf[2] as usize + 2)
            }
            FC_WRITE_MULTI => Some(8),
            // Unknown expectation: fall back to the actual func on the wire.
            _ => match func {
                FC_READ_HOLDING | FC_READ_INPUT => {
                    if self.buf.len() < 3 {
                        return None;
                    }
                    Some(3 + self.buf[2] as usize + 2)
                }
                FC_WRITE_MULTI => Some(8),
                _ => None,
            },
        }
    }

    /// Try to take one complete frame of `expected_func`. Returns:
    ///  - `None`              if not enough bytes are buffered yet,
    ///  - `Some(Ok(frame))`   on a CRC-valid frame (consumed from the buffer),
    ///  - `Some(Err(..))`     on CRC mismatch, a device exception, or func mismatch
    ///                        (the frame is still consumed so the stream stays in sync).
    pub fn try_take(&mut self, expected_func: u8) -> Option<Result<Frame, ModbusError>> {
        let total = self.frame_len(expected_func)?;
        if self.buf.len() < total {
            return None;
        }
        // Consume exactly `total` logical bytes.
        let frame: Vec<u8> = self.buf.drain(..total).collect();

        let body = &frame[..total - 2];
        let got_crc = (frame[total - 2] as u16) | ((frame[total - 1] as u16) << 8);
        let want_crc = crc16(body);
        if got_crc != want_crc {
            return Some(Err(ModbusError::BadCrc { expected: want_crc, got: got_crc }));
        }

        let id = body[0];
        let func = body[1];

        if func & 0x80 != 0 {
            let code = if body.len() >= 3 { body[2] } else { 0 };
            return Some(Err(ModbusError::Exception { func, code }));
        }

        // Function mismatch (and not an exception): surface but still consumed.
        let expected_norm = match expected_func {
            FC_READ_HOLDING | FC_READ_INPUT | FC_WRITE_MULTI => expected_func,
            _ => func, // caller didn't pin a function; accept whatever is on the wire
        };
        if func != expected_norm {
            return Some(Err(ModbusError::UnexpectedFunc { expected: expected_norm, got: func }));
        }

        let data: Vec<u8> = match func {
            FC_READ_HOLDING | FC_READ_INPUT => {
                // body = [id][func][bytecount][data..]
                body.get(3..).unwrap_or(&[]).to_vec()
            }
            FC_WRITE_MULTI => {
                // body = [id][func][start_hi][start_lo][cnt_hi][cnt_lo]
                body.get(2..).unwrap_or(&[]).to_vec()
            }
            _ => body.get(2..).unwrap_or(&[]).to_vec(),
        };

        Some(Ok(Frame { id, func, data }))
    }
}

/// Decode the body of an FC03/04 read response (already stripped of the
/// bytecount, i.e. `Frame.data`) into big-endian 16-bit registers.
/// A trailing odd byte (malformed) is ignored.
pub fn regs_from_read(data: &[u8]) -> Vec<u16> {
    data.chunks_exact(2)
        .map(|c| ((c[0] as u16) << 8) | c[1] as u16)
        .collect()
}

// ── tests ─────────────────────────────────────────────────────────────────────

#[cfg(test)]
mod tests {
    use super::*;

    /// (1) Reference CRC vector from modbussimple.cpp's commented `test()`:
    /// crc16([0x01,0x0F,0x00,0x13,0x00,0x0A,0x02,0xCD,0x01]) == 0xCB72,
    /// stored in the frame as ...0x72,0xCB (lo, hi).
    #[test]
    fn crc16_reference_vector() {
        let v = [0x01u8, 0x0F, 0x00, 0x13, 0x00, 0x0A, 0x02, 0xCD, 0x01];
        let c = crc16(&v);
        assert_eq!(c, 0xCB72, "got 0x{c:04X}");
        // and the on-wire byte order is lo then hi:
        assert_eq!((c & 0xff) as u8, 0x72);
        assert_eq!((c >> 8) as u8, 0xCB);
    }

    /// crc16 of empty input is the init value.
    #[test]
    fn crc16_empty_is_init() {
        assert_eq!(crc16(&[]), 0xFFFF);
    }

    /// (2) encode_read round-trip: byte-for-byte manual layout + CRC tail.
    #[test]
    fn encode_read_layout_and_crc() {
        // Read FC04, id=0x01, start=0x0010, count=0x0004
        let f = encode_read(0x01, FC_READ_INPUT, 0x0010, 0x0004);
        assert_eq!(f.len(), 8);
        assert_eq!(&f[..6], &[0x01, 0x04, 0x00, 0x10, 0x00, 0x04]);
        // CRC over the first 6 bytes, lo then hi.
        let crc = crc16(&f[..6]);
        assert_eq!(f[6], (crc & 0xff) as u8);
        assert_eq!(f[7], (crc >> 8) as u8);

        // Decode it back as if it were a response of the same shape would not
        // apply (request layout != response), so just verify the header fields:
        assert_eq!(f[0], 0x01); // id
        assert_eq!(f[1], 0x04); // func
        assert_eq!(((f[2] as u16) << 8) | f[3] as u16, 0x0010); // start
        assert_eq!(((f[4] as u16) << 8) | f[5] as u16, 0x0004); // count
    }

    /// FC03 read of a register whose response payload contains a 0x72 byte must
    /// arrive on the wire as ...72 72... and decode back to a single 0x72.
    #[test]
    fn unescape_doubled_dle_in_response() {
        // Build a logical FC03 response: id=0x01 func=0x03 bytecount=0x02
        // data = [0x72, 0xAB] (register 0x72AB), then CRC (lo, hi).
        let mut logical = vec![0x01u8, 0x03, 0x02, 0x72, 0xAB];
        let crc = crc16(&logical);
        logical.push((crc & 0xff) as u8);
        logical.push((crc >> 8) as u8);

        // Escape for the wire: every 0x72 becomes 0x72 0x72.
        let mut wire = Vec::new();
        for &b in &logical {
            if b == DLE {
                wire.push(DLE);
                wire.push(DLE);
            } else {
                wire.push(b);
            }
        }
        // The data 0x72 must have been doubled (the CRC here has no 0x72).
        assert!(wire.windows(2).any(|w| w == [DLE, DLE]));
        assert!(wire.len() > logical.len());

        let mut d = Decoder::new();
        d.push(&wire);
        let frame = d.try_take(FC_READ_HOLDING).unwrap().unwrap();
        assert_eq!(frame.id, 0x01);
        assert_eq!(frame.func, 0x03);
        assert_eq!(frame.data, vec![0x72, 0xAB]); // un-escaped to a single 0x72
        assert_eq!(regs_from_read(&frame.data), vec![0x72AB]);
        assert_eq!(d.buffered(), 0);
    }

    /// (3b) A 0x72 split across two pushes (lone DLE held, paired later).
    #[test]
    fn unescape_dle_split_across_pushes() {
        let mut logical = vec![0x01u8, 0x03, 0x02, 0x72, 0x10];
        let crc = crc16(&logical);
        logical.push((crc & 0xff) as u8);
        logical.push((crc >> 8) as u8);
        let mut wire = Vec::new();
        for &b in &logical {
            if b == DLE {
                wire.push(DLE);
                wire.push(DLE);
            } else {
                wire.push(b);
            }
        }
        // Find a split point right between a doubled DLE pair.
        let split = wire.windows(2).position(|w| w == [DLE, DLE]).unwrap() + 1;
        let mut d = Decoder::new();
        d.push(&wire[..split]); // ends on a lone 0x72
        assert!(d.try_take(FC_READ_HOLDING).is_none()); // can't complete yet
        d.push(&wire[split..]); // supplies the pair + rest
        let frame = d.try_take(FC_READ_HOLDING).unwrap().unwrap();
        assert_eq!(frame.data, vec![0x72, 0x10]);
    }

    /// (4) encode_write_multi lengths and layout.
    #[test]
    fn encode_write_multi_lengths() {
        // Two registers: 9 header/tail bytes + 2*2 data = 13.
        let f = encode_write_multi(0x01, 0x0020, &[0x1234, 0x5678]);
        assert_eq!(f.len(), 9 + 4);
        assert_eq!(f[0], 0x01); // id
        assert_eq!(f[1], 0x10); // func
        assert_eq!(((f[2] as u16) << 8) | f[3] as u16, 0x0020); // start
        assert_eq!(((f[4] as u16) << 8) | f[5] as u16, 0x0002); // count
        assert_eq!(f[6], 0x04); // bytecount
        assert_eq!(&f[7..11], &[0x12, 0x34, 0x56, 0x78]); // big-endian data
        let crc = crc16(&f[..f.len() - 2]);
        assert_eq!(f[f.len() - 2], (crc & 0xff) as u8);
        assert_eq!(f[f.len() - 1], (crc >> 8) as u8);

        // Single via multi: count=1, bytecount=2, total 9+2 = 11.
        let s = encode_write_single_via_multi(0x02, 0x0005, 0xBEEF);
        assert_eq!(s.len(), 9 + 2);
        assert_eq!(s[1], 0x10);
        assert_eq!(((s[4] as u16) << 8) | s[5] as u16, 0x0001); // count=1
        assert_eq!(s[6], 0x02); // bytecount
        assert_eq!(&s[7..9], &[0xBE, 0xEF]);

        // Empty write: count=0, bytecount=0, total = 9.
        let e = encode_write_multi(0x01, 0x0000, &[]);
        assert_eq!(e.len(), 9);
        assert_eq!(e[6], 0x00);
    }

    /// Decode a well-formed FC10 acknowledgement (no escaping needed).
    #[test]
    fn decode_fc10_ack() {
        // [id][0x10][start_hi][start_lo][cnt_hi][cnt_lo][crc_lo][crc_hi]
        let mut logical = vec![0x01u8, 0x10, 0x00, 0x20, 0x00, 0x02];
        let crc = crc16(&logical);
        logical.push((crc & 0xff) as u8);
        logical.push((crc >> 8) as u8);
        let mut d = Decoder::new();
        d.push(&logical);
        let frame = d.try_take(FC_WRITE_MULTI).unwrap().unwrap();
        assert_eq!(frame.id, 0x01);
        assert_eq!(frame.func, 0x10);
        assert_eq!(frame.data, vec![0x00, 0x20, 0x00, 0x02]);
    }

    /// Decode a Modbus exception response (func | 0x80) -> Exception error.
    #[test]
    fn decode_exception() {
        // [id][func|0x80][errcode][crc_lo][crc_hi] — example 0x01 0x8F 0x02
        let mut logical = vec![0x01u8, 0x8F, 0x02];
        let crc = crc16(&logical);
        logical.push((crc & 0xff) as u8);
        logical.push((crc >> 8) as u8);
        // This matches the C++ test comment b3 = {0x01,0x8F,0x02,0xC5,0xF1}.
        assert_eq!(logical, vec![0x01, 0x8F, 0x02, 0xC5, 0xF1]);
        let mut d = Decoder::new();
        d.push(&logical);
        let r = d.try_take(FC_WRITE_MULTI).unwrap();
        assert_eq!(r, Err(ModbusError::Exception { func: 0x8F, code: 0x02 }));
    }

    /// A corrupted CRC yields a BadCrc error and is consumed (kept in sync).
    #[test]
    fn decode_bad_crc() {
        let mut logical = vec![0x01u8, 0x03, 0x02, 0x00, 0x05];
        let crc = crc16(&logical);
        logical.push((crc & 0xff) as u8 ^ 0xFF); // corrupt lo
        logical.push((crc >> 8) as u8);
        let mut d = Decoder::new();
        d.push(&logical);
        match d.try_take(FC_READ_HOLDING).unwrap() {
            Err(ModbusError::BadCrc { .. }) => {}
            other => panic!("expected BadCrc, got {other:?}"),
        }
        assert_eq!(d.buffered(), 0); // consumed
    }

    /// Partial input returns None until the full frame is present.
    #[test]
    fn partial_frame_pending() {
        let mut logical = vec![0x01u8, 0x03, 0x02, 0x00, 0x05];
        let crc = crc16(&logical);
        logical.push((crc & 0xff) as u8);
        logical.push((crc >> 8) as u8);
        let mut d = Decoder::new();
        d.push(&logical[..4]);
        assert!(d.try_take(FC_READ_HOLDING).is_none());
        d.push(&logical[4..]);
        let frame = d.try_take(FC_READ_HOLDING).unwrap().unwrap();
        assert_eq!(regs_from_read(&frame.data), vec![0x0005]);
    }

    #[test]
    fn regs_from_read_pairs() {
        assert_eq!(regs_from_read(&[0x12, 0x34, 0xAB, 0xCD]), vec![0x1234, 0xABCD]);
        assert_eq!(regs_from_read(&[]), Vec::<u16>::new());
        // odd trailing byte ignored
        assert_eq!(regs_from_read(&[0x00, 0x01, 0xFF]), vec![0x0001]);
    }
}
