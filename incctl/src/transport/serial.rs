use super::Transport;
use anyhow::{bail, Result};

pub struct SerialTransport {
    pub dev: String,
    pub baud: u32,
}

impl SerialTransport {
    pub fn new(dev: String, baud: u32) -> Self {
        Self { dev, baud }
    }
}

impl Transport for SerialTransport {
    fn connect(&mut self) -> Result<()> {
        bail!("SerialTransport not implemented (dev={}, baud={})", self.dev, self.baud)
    }
    fn read_line(&mut self) -> Result<Option<String>> {
        unimplemented!("SerialTransport::read_line")
    }
    fn write_line(&mut self, _line: &str) -> Result<()> {
        unimplemented!("SerialTransport::write_line")
    }
    fn is_connected(&self) -> bool {
        false
    }
    fn as_any(&self) -> &dyn std::any::Any {
        self
    }
}
