use super::Transport;
use anyhow::{anyhow, Result};
use std::io::{BufRead, BufReader, Write};
use std::net::TcpStream;
use std::sync::mpsc::{channel, Receiver, TryRecvError};
use std::thread;

pub struct TcpTransport {
    addr: String,
    stream: Option<TcpStream>,
    rx: Option<Receiver<String>>,
    connected: bool,
}

impl TcpTransport {
    pub fn new(addr: String) -> Self {
        Self { addr, stream: None, rx: None, connected: false }
    }
}

impl Transport for TcpTransport {
    fn connect(&mut self) -> Result<()> {
        let stream = TcpStream::connect(&self.addr)?;
        let reader_stream = stream.try_clone()?;
        let (tx, rx) = channel::<String>();
        thread::spawn(move || {
            let mut reader = BufReader::new(reader_stream);
            let mut buf = String::new();
            loop {
                buf.clear();
                match reader.read_line(&mut buf) {
                    Ok(0) => break, // EOF
                    Ok(_) => {
                        let line = buf.trim_end_matches(['\r', '\n']).to_string();
                        if tx.send(line).is_err() {
                            break;
                        }
                    }
                    Err(_) => break,
                }
            }
        });
        self.stream = Some(stream);
        self.rx = Some(rx);
        self.connected = true;
        Ok(())
    }

    fn read_line(&mut self) -> Result<Option<String>> {
        let rx = self.rx.as_ref().ok_or_else(|| anyhow!("not connected"))?;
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
}
