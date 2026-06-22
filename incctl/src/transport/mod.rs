pub mod tcp;
pub mod serial;

use anyhow::Result;

pub trait Transport {
    fn connect(&mut self) -> Result<()>;
    /// Non-blocking: `Ok(Some(line))` if a full line is ready, `Ok(None)` if not yet.
    fn read_line(&mut self) -> Result<Option<String>>;
    fn write_line(&mut self, line: &str) -> Result<()>;
    fn is_connected(&self) -> bool;
    /// Downcast hook used only by tests to inspect a concrete `MockTransport`.
    #[allow(dead_code)]
    fn as_any(&self) -> &dyn std::any::Any;
}

/// In-memory transport for tests: feeds canned lines, records writes.
#[cfg(test)]
pub struct MockTransport {
    incoming: std::collections::VecDeque<String>,
    pub written: Vec<String>,
    connected: bool,
}

#[cfg(test)]
impl MockTransport {
    pub fn new(lines: Vec<String>) -> Self {
        Self { incoming: lines.into_iter().collect(), written: Vec::new(), connected: false }
    }
    pub fn sent(&self) -> &[String] {
        &self.written
    }
}

#[cfg(test)]
impl Transport for MockTransport {
    fn connect(&mut self) -> Result<()> {
        self.connected = true;
        Ok(())
    }
    fn read_line(&mut self) -> Result<Option<String>> {
        Ok(self.incoming.pop_front())
    }
    fn write_line(&mut self, line: &str) -> Result<()> {
        self.written.push(line.to_string());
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

    #[test]
    fn mock_feeds_and_records() {
        let mut m = MockTransport::new(vec!["ok pong".into(), "val xl.odr=104".into()]);
        assert!(!m.is_connected());
        m.connect().unwrap();
        assert!(m.is_connected());
        m.write_line("get xl.odr").unwrap();
        assert_eq!(m.sent(), &["get xl.odr".to_string()]);
        assert_eq!(m.read_line().unwrap().as_deref(), Some("ok pong"));
        assert_eq!(m.read_line().unwrap().as_deref(), Some("val xl.odr=104"));
        assert_eq!(m.read_line().unwrap(), None);
    }
}
