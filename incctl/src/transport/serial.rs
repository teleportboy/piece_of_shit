use super::Transport;
use anyhow::Result;

/// Framing mode for the serial reader (text lines vs raw Modbus bytes).
#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Framing {
    Lines,
    Bytes,
}

pub struct SerialTransport {
    pub dev: String,
    pub baud: u32,
    framing: Framing,
    #[cfg(feature = "serial")]
    port: Option<Box<dyn serialport::SerialPort>>,
    /// Bytes read but not yet split into a line (text mode only).
    #[cfg(feature = "serial")]
    line_buf: Vec<u8>,
    #[cfg(feature = "serial")]
    connected: bool,
}

impl SerialTransport {
    pub fn new(dev: String, baud: u32) -> Self {
        Self {
            dev,
            baud,
            framing: Framing::Lines,
            #[cfg(feature = "serial")]
            port: None,
            #[cfg(feature = "serial")]
            line_buf: Vec::new(),
            #[cfg(feature = "serial")]
            connected: false,
        }
    }

    /// Construct a serial transport that delivers raw byte chunks (Modbus backend).
    pub fn new_bytes(dev: String, baud: u32) -> Self {
        let mut t = Self::new(dev, baud);
        t.framing = Framing::Bytes;
        t
    }
}

#[cfg(feature = "serial")]
impl Transport for SerialTransport {
    fn connect(&mut self) -> Result<()> {
        use std::time::Duration;
        // 8N1 @ baud, short non-blocking-ish read timeout so read_* never stalls the loop.
        let port = serialport::new(&self.dev, self.baud)
            .data_bits(serialport::DataBits::Eight)
            .parity(serialport::Parity::None)
            .stop_bits(serialport::StopBits::One)
            .flow_control(serialport::FlowControl::None)
            .timeout(Duration::from_millis(10))
            .open()
            .map_err(|e| anyhow::anyhow!("open {} @ {}: {e}", self.dev, self.baud))?;
        self.port = Some(port);
        self.line_buf.clear();
        self.connected = true;
        Ok(())
    }

    fn read_line(&mut self) -> Result<Option<String>> {
        use std::io::Read;
        let port = self.port.as_mut().ok_or_else(|| anyhow::anyhow!("not connected"))?;
        // Drain whatever is available into the line buffer.
        let mut tmp = [0u8; 256];
        loop {
            match port.read(&mut tmp) {
                Ok(0) => break,
                Ok(n) => self.line_buf.extend_from_slice(&tmp[..n]),
                Err(ref e) if e.kind() == std::io::ErrorKind::TimedOut => break,
                Err(e) => return Err(e.into()),
            }
        }
        // Pop one complete line if present.
        if let Some(pos) = self.line_buf.iter().position(|&b| b == b'\n') {
            let line: Vec<u8> = self.line_buf.drain(..=pos).collect();
            let s = String::from_utf8_lossy(&line)
                .trim_end_matches(['\r', '\n'])
                .to_string();
            return Ok(Some(s));
        }
        Ok(None)
    }

    fn write_line(&mut self, line: &str) -> Result<()> {
        use std::io::Write;
        let port = self.port.as_mut().ok_or_else(|| anyhow::anyhow!("not connected"))?;
        port.write_all(b"\n")?;
        port.write_all(line.as_bytes())?;
        port.write_all(b"\n")?;
        port.flush()?;
        Ok(())
    }

    fn write_bytes(&mut self, bytes: &[u8]) -> Result<()> {
        use std::io::Write;
        let port = self.port.as_mut().ok_or_else(|| anyhow::anyhow!("not connected"))?;
        port.write_all(bytes)?;
        port.flush()?;
        Ok(())
    }

    fn read_bytes(&mut self) -> Result<Vec<u8>> {
        use std::io::Read;
        let port = self.port.as_mut().ok_or_else(|| anyhow::anyhow!("not connected"))?;
        let mut out = Vec::new();
        let mut tmp = [0u8; 256];
        loop {
            match port.read(&mut tmp) {
                Ok(0) => break,
                Ok(n) => out.extend_from_slice(&tmp[..n]),
                Err(ref e) if e.kind() == std::io::ErrorKind::TimedOut => break,
                Err(e) => return Err(e.into()),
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

// Stub used when the optional `serialport` dependency is not compiled in.
#[cfg(not(feature = "serial"))]
impl Transport for SerialTransport {
    fn connect(&mut self) -> Result<()> {
        let _ = self.framing;
        anyhow::bail!(
            "serial support not compiled in (rebuild with --features serial); dev={}, baud={}",
            self.dev,
            self.baud
        )
    }
    fn read_line(&mut self) -> Result<Option<String>> {
        anyhow::bail!("serial support not compiled in")
    }
    fn write_line(&mut self, _line: &str) -> Result<()> {
        anyhow::bail!("serial support not compiled in")
    }
    fn is_connected(&self) -> bool {
        false
    }
    fn as_any(&self) -> &dyn std::any::Any {
        self
    }
}
