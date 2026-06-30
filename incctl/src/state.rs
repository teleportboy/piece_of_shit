// state.rs — AppState + apply(Msg)
// Consumes Msg/Telemetry/Cap from proto.rs; tracks connection, config, caps,
// last telemetry, raw history log, output lines, and active stream info.

use crate::proto::{Cap, Msg, Telemetry};
use ratatui::text::Line;
use std::collections::BTreeMap;

#[derive(Debug, Clone, PartialEq)]
pub struct StreamInfo {
    pub hz: u32,
    pub raw: bool,
    pub view: String,
}

#[derive(Default)]
pub struct AppState {
    pub connected: bool,
    pub config: BTreeMap<String, String>,
    pub caps: BTreeMap<String, Cap>,
    pub last_tel: Option<Telemetry>,
    /// 3 метода угла (accel12/accel16/accel+gyro), считаются движком в app на каждый
    /// сэмпл — те же значения, что пишутся в .csv. Показываются в панели «углы».
    pub last_angles: Option<crate::angles::Angles3>,
    pub history: Vec<String>,
    pub output: Vec<Line<'static>>,
    pub stream: Option<StreamInfo>,
}

impl AppState {
    pub fn new() -> Self {
        Self::default()
    }

    pub fn push_output(&mut self, line: Line<'static>) {
        self.output.push(line);
        const CAP: usize = 5000;
        if self.output.len() > CAP {
            let drop = self.output.len() - CAP;
            self.output.drain(0..drop);
        }
    }

    pub fn apply(&mut self, m: Msg) {
        match m {
            Msg::Val { name, value, .. } => {
                self.config.insert(name, value);
            }
            Msg::Ok(payload) => self.apply_ok(&payload),
            Msg::Cap(c) => {
                self.caps.insert(c.name.clone(), c);
            }
            Msg::Tel(t) => {
                self.last_tel = Some(t);
            }
            Msg::Reg { .. } => { /* rendered by views, no state mutation */ }
            Msg::Evt(e) => {
                self.history.push(format!("evt {} ms={}", e.kind, e.ms));
            }
            Msg::Err(e) => self.history.push(format!("err {e}")),
            Msg::Info(s) | Msg::Log(s) => self.history.push(s),
            Msg::End(_) => {}
        }
    }

    fn apply_ok(&mut self, payload: &str) {
        // "ok stream=on hz=20" / "ok stream=off" / "ok <param>=<v>"
        if payload.starts_with("stream=on") {
            let hz = kv_num(payload, "hz").unwrap_or(20);
            let raw = payload.contains("raw=1");
            let view = self
                .stream
                .as_ref()
                .map(|s| s.view.clone())
                .unwrap_or_else(|| "accel".into());
            self.stream = Some(StreamInfo { hz, raw, view });
            return;
        }
        if payload.starts_with("stream=off") {
            self.stream = None;
            return;
        }
        // "ok <param>=<v>": treat first token's k=v as a config update.
        if let Some(tok) = payload.split_whitespace().next() {
            if let Some((k, v)) = tok.split_once('=') {
                if !k.starts_with("reg") && k != "save" && k != "fifo" && k != "selftest" {
                    self.config.insert(k.to_string(), v.to_string());
                }
            }
        }
    }
}

fn kv_num(s: &str, key: &str) -> Option<u32> {
    for tok in s.split_whitespace() {
        if let Some((k, v)) = tok.split_once('=') {
            if k == key {
                return v.parse().ok();
            }
        }
    }
    None
}

// ── tests ─────────────────────────────────────────────────────────────────────

#[cfg(test)]
mod tests {
    use super::*;
    use crate::proto::{parse_line, Msg};

    #[test]
    fn val_updates_config() {
        let mut s = AppState::new();
        s.apply(parse_line("val xl.odr=104 unit=Hz"));
        assert_eq!(s.config.get("xl.odr").map(String::as_str), Some("104"));
    }

    #[test]
    fn ok_set_updates_config() {
        let mut s = AppState::new();
        s.apply(parse_line("ok xl.fs=4"));
        assert_eq!(s.config.get("xl.fs").map(String::as_str), Some("4"));
    }

    #[test]
    fn tel_updates_last() {
        let mut s = AppState::new();
        s.apply(parse_line("tel ms=7 xl_mg=1,2,3"));
        assert_eq!(s.last_tel.as_ref().unwrap().ms, 7);
        assert_eq!(s.last_tel.as_ref().unwrap().xl_mg, Some([1, 2, 3]));
    }

    #[test]
    fn ok_stream_on_sets_stream_off_clears() {
        let mut s = AppState::new();
        s.apply(parse_line("ok stream=on hz=20"));
        assert_eq!(s.stream.as_ref().unwrap().hz, 20);
        s.apply(parse_line("ok stream=off"));
        assert!(s.stream.is_none());
    }

    #[test]
    fn cap_stored_by_name() {
        let mut s = AppState::new();
        s.apply(parse_line(
            "cap name=xl.fs kind=param group=accel use=core access=rw type=enum vals=2,4,8,16",
        ));
        assert_eq!(s.caps.get("xl.fs").unwrap().vals.as_deref(), Some("2,4,8,16"));
    }

    #[test]
    fn matches_msg_log_pushes_history() {
        let mut s = AppState::new();
        s.apply(Msg::Log("hello".into()));
        assert_eq!(s.history.last().map(String::as_str), Some("hello"));
    }
}
