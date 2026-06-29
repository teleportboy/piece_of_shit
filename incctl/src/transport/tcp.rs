use super::Transport;
use anyhow::{anyhow, Result};
use std::io::{BufRead, BufReader, Read, Write};
use std::net::TcpStream;
use std::sync::mpsc::{channel, Receiver, TryRecvError};
use std::thread;

/// What the reader thread emits: text lines (text protocol) or raw byte chunks
/// (Modbus). Chosen once at construction; binary must not be line-mangled.
#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Framing {
    Lines,
    Bytes,
}

pub struct TcpTransport {
    addr: String,
    framing: Framing,
    stream: Option<TcpStream>,
    rx_lines: Option<Receiver<String>>,
    rx_bytes: Option<Receiver<Vec<u8>>>,
    connected: bool,
}

impl TcpTransport {
    pub fn new(addr: String) -> Self {
        Self {
            addr,
            framing: Framing::Lines,
            stream: None,
            rx_lines: None,
            rx_bytes: None,
            connected: false,
        }
    }

    /// Construct a transport whose reader thread delivers raw byte chunks
    /// (for the Modbus backend).
    pub fn new_bytes(addr: String) -> Self {
        let mut t = Self::new(addr);
        t.framing = Framing::Bytes;
        t
    }
}

impl Transport for TcpTransport {
    fn connect(&mut self) -> Result<()> {
        let stream = TcpStream::connect(&self.addr)?;
        let reader_stream = stream.try_clone()?;
        match self.framing {
            Framing::Lines => {
                let (tx, rx) = channel::<String>();
                thread::spawn(move || {
                    let mut reader = BufReader::new(reader_stream);
                    // Read raw bytes up to '\n', then decode lossily. RS485 idle noise and
                    // half-duplex collision artifacts inject non-UTF-8 bytes; reading into a
                    // String via read_line() would return InvalidData and KILL this thread on
                    // the first garbage byte. read_until + from_utf8_lossy keeps it alive —
                    // a corrupt line just becomes an unparsable Log, not a dead transport.
                    let mut buf: Vec<u8> = Vec::new();
                    loop {
                        buf.clear();
                        match reader.read_until(b'\n', &mut buf) {
                            Ok(0) => break, // EOF
                            Ok(_) => {
                                let line = String::from_utf8_lossy(&buf);
                                let line = line.trim_end_matches(['\r', '\n']).to_string();
                                if tx.send(line).is_err() {
                                    break;
                                }
                            }
                            Err(_) => break,
                        }
                    }
                });
                self.rx_lines = Some(rx);
            }
            Framing::Bytes => {
                let (tx, rx) = channel::<Vec<u8>>();
                thread::spawn(move || {
                    let mut reader = reader_stream;
                    let mut buf = [0u8; 512];
                    loop {
                        match reader.read(&mut buf) {
                            Ok(0) => break, // EOF
                            Ok(n) => {
                                if tx.send(buf[..n].to_vec()).is_err() {
                                    break;
                                }
                            }
                            Err(_) => break,
                        }
                    }
                });
                self.rx_bytes = Some(rx);
            }
        }
        self.stream = Some(stream);
        self.connected = true;
        Ok(())
    }

    fn read_line(&mut self) -> Result<Option<String>> {
        let rx = self.rx_lines.as_ref().ok_or_else(|| anyhow!("not connected"))?;
        match rx.try_recv() {
            Ok(line) => Ok(Some(line)),
            Err(TryRecvError::Empty) => Ok(None),
            Err(TryRecvError::Disconnected) => {
                self.connected = false;
                Ok(None)
            }
        }
    }

    fn write_line(&mut self, line: &str) -> Result<()> {
        let s = self.stream.as_mut().ok_or_else(|| anyhow!("not connected"))?;
        // Leading newline flushes any residual partial line (RS485 idle-noise) sitting
        // in the device's RX line buffer, so this command parses cleanly on its own line.
        s.write_all(b"\n")?;
        s.write_all(line.as_bytes())?;
        s.write_all(b"\n")?;
        s.flush()?;
        Ok(())
    }

    fn write_bytes(&mut self, bytes: &[u8]) -> Result<()> {
        let s = self.stream.as_mut().ok_or_else(|| anyhow!("not connected"))?;
        // Modbus request: raw bytes verbatim, no escaping, no line terminators.
        s.write_all(bytes)?;
        s.flush()?;
        Ok(())
    }

    fn read_bytes(&mut self) -> Result<Vec<u8>> {
        let rx = self.rx_bytes.as_ref().ok_or_else(|| anyhow!("not connected (byte mode)"))?;
        let mut out = Vec::new();
        loop {
            match rx.try_recv() {
                Ok(chunk) => out.extend_from_slice(&chunk),
                Err(TryRecvError::Empty) => break,
                Err(TryRecvError::Disconnected) => {
                    self.connected = false;
                    break;
                }
            }
        }
        Ok(out)
    }

    fn is_connected(&self) -> bool {
        self.connected
    }
    fn as_any(&self) -> &dyn std::any::Any {
        self
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::transport::Transport;
    use std::io::Write as _;
    use std::net::TcpListener;

    #[test]
    fn tcp_roundtrip_loopback() {
        let listener = TcpListener::bind("127.0.0.1:0").unwrap();
        let addr = listener.local_addr().unwrap().to_string();
        let server = std::thread::spawn(move || {
            let (mut sock, _) = listener.accept().unwrap();
            // wait for one command line, then reply
            let mut br = BufReader::new(sock.try_clone().unwrap());
            // write_line prepends a flush newline; skip the empty leading line.
            let mut cmd = String::new();
            loop {
                cmd.clear();
                br.read_line(&mut cmd).unwrap();
                if !cmd.trim().is_empty() {
                    break;
                }
            }
            assert_eq!(cmd, "ping\n");
            sock.write_all(b"ok pong fw=1.0 who=0x6a up_ms=1\n").unwrap();
        });

        let mut t = TcpTransport::new(addr);
        t.connect().unwrap();
        t.write_line("ping").unwrap();
        // poll until the reader thread delivers the line
        let mut got = None;
        for _ in 0..200 {
            if let Some(l) = t.read_line().unwrap() {
                got = Some(l);
                break;
            }
            std::thread::sleep(std::time::Duration::from_millis(5));
        }
        assert_eq!(got.as_deref(), Some("ok pong fw=1.0 who=0x6a up_ms=1"));
        server.join().unwrap();
    }

    #[test]
    fn tcp_binary_roundtrip_loopback() {
        let listener = TcpListener::bind("127.0.0.1:0").unwrap();
        let addr = listener.local_addr().unwrap().to_string();
        let server = std::thread::spawn(move || {
            let (mut sock, _) = listener.accept().unwrap();
            let mut req = [0u8; 8];
            sock.read_exact(&mut req).unwrap();
            // echo a canned binary reply (with a 0x72 to exercise the byte path)
            sock.write_all(&[0x01, 0x03, 0x02, 0x72, 0xAB, 0xCC, 0xDD]).unwrap();
            req
        });

        let mut t = TcpTransport::new_bytes(addr);
        t.connect().unwrap();
        t.write_bytes(&[0x01, 0x03, 0x00, 0x04, 0x00, 0x01, 0x00, 0x00]).unwrap();
        let mut got = Vec::new();
        for _ in 0..200 {
            got.extend(t.read_bytes().unwrap());
            if got.len() >= 7 {
                break;
            }
            std::thread::sleep(std::time::Duration::from_millis(5));
        }
        assert_eq!(got, vec![0x01, 0x03, 0x02, 0x72, 0xAB, 0xCC, 0xDD]);
        let req = server.join().unwrap();
        assert_eq!(req, [0x01, 0x03, 0x00, 0x04, 0x00, 0x01, 0x00, 0x00]);
    }
}
