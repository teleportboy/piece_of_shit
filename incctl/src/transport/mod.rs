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

    // ── binary path (Modbus backend) ───────────────────────────────────────────
    // The text path is line-framed; Modbus is byte-framed and must NOT mangle
    // bytes. These default to "unsupported" so existing transports keep working
    // until they implement them.

    /// Send a raw byte frame as-is (no escaping, no line terminators).
    fn write_bytes(&mut self, _bytes: &[u8]) -> Result<()> {
        anyhow::bail!("write_bytes not supported by this transport")
    }

    /// Non-blocking: drain whatever raw bytes are available right now.
    /// Returns an empty Vec when nothing is buffered yet.
    fn read_bytes(&mut self) -> Result<Vec<u8>> {
        anyhow::bail!("read_bytes not supported by this transport")
    }
}

/// In-memory transport for tests: feeds canned lines, records writes.
#[cfg(test)]
pub struct MockTransport {
    incoming: std::collections::VecDeque<String>,
    pub written: Vec<String>,
    connected: bool,
    /// Bytes currently readable (the "device reply on the wire").
    incoming_bytes: std::collections::VecDeque<u8>,
    /// Queued replies: each `write_bytes` releases the next one into `incoming_bytes`.
    /// This models half-duplex: the device only answers *after* a request, so a
    /// pre-request drain of idle noise can't swallow the reply.
    reply_queue: std::collections::VecDeque<Vec<u8>>,
    pub written_bytes: Vec<Vec<u8>>,
}

#[cfg(test)]
impl MockTransport {
    pub fn new(lines: Vec<String>) -> Self {
        Self {
            incoming: lines.into_iter().collect(),
            written: Vec::new(),
            connected: false,
            incoming_bytes: std::collections::VecDeque::new(),
            reply_queue: std::collections::VecDeque::new(),
            written_bytes: Vec::new(),
        }
    }
    pub fn sent(&self) -> &[String] {
        &self.written
    }
    /// Queue a reply the device will send back after the next `write_bytes`.
    /// Call once per expected request, in order.
    pub fn feed_bytes(&mut self, bytes: &[u8]) {
        self.reply_queue.push_back(bytes.to_vec());
    }
    pub fn sent_bytes(&self) -> &[Vec<u8>] {
        &self.written_bytes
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
    fn write_bytes(&mut self, bytes: &[u8]) -> Result<()> {
        self.written_bytes.push(bytes.to_vec());
        // Release the queued reply for this request (half-duplex).
        if let Some(reply) = self.reply_queue.pop_front() {
            self.incoming_bytes.extend(reply);
        }
        Ok(())
    }
    fn read_bytes(&mut self) -> Result<Vec<u8>> {
        // Hand back everything currently buffered in one chunk.
        Ok(self.incoming_bytes.drain(..).collect())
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
