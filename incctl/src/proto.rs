// proto.rs — Msg enum + parse_line + encode helpers
// Implements the wire-protocol contract (see docs/PROTOCOL.md).

#[derive(Debug, Clone, PartialEq, Default)]
pub struct Telemetry {
    pub ms: u64,
    pub xl_mg: Option<[i32; 3]>,
    pub g_mdps: Option<[i32; 3]>,
    pub temp_c: Option<f32>,
    pub st: Option<u8>,
    pub raw: bool,
}

#[derive(Debug, Clone, PartialEq, Default)]
pub struct Event {
    pub kind: String,
    pub axis: Option<String>,
    pub tap_kind: Option<String>,
    pub face: Option<String>,
    pub ms: u64,
}

#[derive(Debug, Clone, PartialEq, Default)]
pub struct Cap {
    pub name: String,
    pub kind: String,
    pub group: String,
    pub use_: String,
    pub access: String,
    pub ty: String,
    pub unit: Option<String>,
    pub vals: Option<String>,
    pub min: Option<String>,
    pub max: Option<String>,
}

#[derive(Debug, Clone, PartialEq)]
pub enum Msg {
    Ok(String),
    Err(String),
    Val { name: String, value: String, unit: Option<String> },
    Reg { addr: u8, val: u8, name: String },
    Tel(Telemetry),
    Evt(Event),
    Cap(Cap),
    Info(String),
    Log(String),
    End(String),
}

// ── helpers ──────────────────────────────────────────────────────────────────

fn rest_after(line: &str) -> &str {
    line.split_once(' ').map(|(_, r)| r).unwrap_or("")
}

fn kv(token: &str) -> Option<(&str, &str)> {
    token.split_once('=')
}

fn parse_u8_hex(s: &str) -> Option<u8> {
    let s = s.strip_prefix("0x").or_else(|| s.strip_prefix("0X")).unwrap_or(s);
    u8::from_str_radix(s, 16).ok()
}

fn parse_triple(s: &str) -> Option<[i32; 3]> {
    let mut it = s.split(',').map(|p| p.trim().parse::<i32>());
    let a = it.next()?.ok()?;
    let b = it.next()?.ok()?;
    let c = it.next()?.ok()?;
    Some([a, b, c])
}

// ── sub-parsers ───────────────────────────────────────────────────────────────

fn parse_val(rest: &str) -> Msg {
    // "<param>=<v> [unit=<u>]"
    let mut name = String::new();
    let mut value = String::new();
    let mut unit = None;
    for tok in rest.split_whitespace() {
        if let Some((k, v)) = kv(tok) {
            if k == "unit" {
                unit = Some(v.to_string());
            } else {
                name = k.to_string();
                value = v.to_string();
            }
        }
    }
    Msg::Val { name, value, unit }
}

fn parse_reg(rest: &str) -> Msg {
    // "0xNN=0xVV name=<NAME>"
    let mut addr = 0u8;
    let mut val = 0u8;
    let mut name = String::new();
    for tok in rest.split_whitespace() {
        if let Some((k, v)) = kv(tok) {
            if k == "name" {
                name = v.to_string();
            } else if let (Some(a), Some(b)) = (parse_u8_hex(k), parse_u8_hex(v)) {
                addr = a;
                val = b;
            }
        }
    }
    Msg::Reg { addr, val, name }
}

fn parse_tel(rest: &str) -> Telemetry {
    let mut t = Telemetry::default();
    for tok in rest.split_whitespace() {
        let Some((k, v)) = kv(tok) else { continue };
        match k {
            "ms"     => t.ms = v.parse().unwrap_or(0),
            "xl_mg"  => t.xl_mg = parse_triple(v),
            "g_mdps" => t.g_mdps = parse_triple(v),
            "temp_c" => t.temp_c = v.parse().ok(),
            "xl"     => { t.xl_mg = parse_triple(v); t.raw = true; }
            "g"      => { t.g_mdps = parse_triple(v); t.raw = true; }
            "temp"   => { t.temp_c = v.parse().ok(); t.raw = true; }
            "st"     => t.st = parse_u8_hex(v),
            _        => {}
        }
    }
    t
}

fn parse_evt(rest: &str) -> Event {
    // payload: "<kind> [key=val ...] ms=<n>"
    let mut e = Event::default();
    let mut first = true;
    for tok in rest.split_whitespace() {
        if first {
            e.kind = tok.to_string();
            first = false;
            continue;
        }
        if let Some((k, v)) = kv(tok) {
            match k {
                "axis" => e.axis     = Some(v.to_string()),
                "kind" => e.tap_kind = Some(v.to_string()),
                "face" => e.face     = Some(v.to_string()),
                "ms"   => e.ms       = v.parse().unwrap_or(0),
                _      => {}
            }
        }
    }
    e
}

fn parse_cap(rest: &str) -> Cap {
    let mut c = Cap::default();
    for tok in rest.split_whitespace() {
        let Some((k, v)) = kv(tok) else { continue };
        match k {
            "name"   => c.name   = v.to_string(),
            "kind"   => c.kind   = v.to_string(),
            "group"  => c.group  = v.to_string(),
            "use"    => c.use_   = v.to_string(),
            "access" => c.access = v.to_string(),
            "type"   => c.ty     = v.to_string(),
            "unit"   => c.unit   = Some(v.to_string()),
            "vals"   => c.vals   = Some(v.to_string()),
            "min"    => c.min    = Some(v.to_string()),
            "max"    => c.max    = Some(v.to_string()),
            _        => {}
        }
    }
    c
}

/// Parse the compact raw-stream line "tickMs ax ay az gx gy gz t" (8 ints, space-
/// separated) emitted by `stream <hz> compact`. Stores raw int16 LSBs (as i32)
/// into Telemetry with raw=true; temp_c holds the raw temp LSB (host decodes °C).
fn parse_raw_stream(line: &str) -> Option<Telemetry> {
    let p: Vec<&str> = line.split_whitespace().collect();
    if p.len() != 8 {
        return None;
    }
    Some(Telemetry {
        ms: p[0].parse::<u64>().ok()?,
        xl_mg: Some([p[1].parse().ok()?, p[2].parse().ok()?, p[3].parse().ok()?]),
        g_mdps: Some([p[4].parse().ok()?, p[5].parse().ok()?, p[6].parse().ok()?]),
        temp_c: Some(p[7].parse::<i32>().ok()? as f32),
        st: None,
        raw: true,
    })
}

// ── public API ────────────────────────────────────────────────────────────────

pub fn parse_line(line: &str) -> Msg {
    let line = line.trim_end_matches(['\r', '\n']);
    let tag = line.split_whitespace().next().unwrap_or("");
    let rest = rest_after(line).to_string();
    match tag {
        "ok"   => Msg::Ok(rest),
        "err"  => Msg::Err(rest),
        "info" => Msg::Info(rest),
        "log"  => Msg::Log(rest),
        "end"  => Msg::End(rest),
        "val"  => parse_val(&rest),
        "reg"  => parse_reg(&rest),
        "tel"  => Msg::Tel(parse_tel(&rest)),
        "evt"  => Msg::Evt(parse_evt(&rest)),
        "cap"  => Msg::Cap(parse_cap(&rest)),
        // compact raw stream ("ms ax ay az gx gy gz t") or unrecognized -> log
        _      => parse_raw_stream(line).map_or_else(|| Msg::Log(line.to_string()), Msg::Tel),
    }
}

// ── tests ─────────────────────────────────────────────────────────────────────

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parse_ok_and_err() {
        assert_eq!(parse_line("ok pong fw=1.0 who=0x6a up_ms=42"),
                   Msg::Ok("pong fw=1.0 who=0x6a up_ms=42".into()));
        assert_eq!(parse_line("err xl.odr range vals=off,12.5,26"),
                   Msg::Err("xl.odr range vals=off,12.5,26".into()));
    }

    #[test]
    fn parse_val_with_and_without_unit() {
        assert_eq!(parse_line("val xl.odr=104 unit=Hz"),
                   Msg::Val { name: "xl.odr".into(), value: "104".into(), unit: Some("Hz".into()) });
        assert_eq!(parse_line("val tap.en=1"),
                   Msg::Val { name: "tap.en".into(), value: "1".into(), unit: None });
    }

    #[test]
    fn parse_reg() {
        assert_eq!(parse_line("reg 0x10=0x40 name=CTRL1_XL"),
                   Msg::Reg { addr: 0x10, val: 0x40, name: "CTRL1_XL".into() });
    }

    #[test]
    fn parse_tel_decoded() {
        let m = parse_line("tel ms=1 xl_mg=1,2,3 temp_c=19.4 st=0x07");
        match m {
            Msg::Tel(t) => {
                assert_eq!(t.ms, 1);
                assert_eq!(t.xl_mg, Some([1, 2, 3]));
                assert_eq!(t.g_mdps, None);
                assert_eq!(t.temp_c, Some(19.4));
                assert_eq!(t.st, Some(0x07));
                assert!(!t.raw);
            }
            _ => panic!("not tel"),
        }
    }

    #[test]
    fn parse_tel_raw() {
        let m = parse_line("tel ms=5 xl=10,-20,30 g=1,2,3 temp=99");
        match m {
            Msg::Tel(t) => {
                assert_eq!(t.xl_mg, Some([10, -20, 30]));
                assert_eq!(t.g_mdps, Some([1, 2, 3]));
                assert!(t.raw);
            }
            _ => panic!("not tel"),
        }
    }

    #[test]
    fn parse_evt() {
        let m = parse_line("evt tap kind=double axis=x ms=88");
        match m {
            Msg::Evt(e) => {
                assert_eq!(e.kind, "tap");
                assert_eq!(e.tap_kind.as_deref(), Some("double"));
                assert_eq!(e.axis.as_deref(), Some("x"));
                assert_eq!(e.ms, 88);
            }
            _ => panic!("not evt"),
        }
    }

    #[test]
    fn parse_cap() {
        let m = parse_line("cap name=xl.fs kind=param group=accel use=core access=rw type=enum unit=g vals=2,4,8,16");
        match m {
            Msg::Cap(c) => {
                assert_eq!(c.name, "xl.fs");
                assert_eq!(c.use_, "core");
                assert_eq!(c.unit.as_deref(), Some("g"));
                assert_eq!(c.vals.as_deref(), Some("2,4,8,16"));
            }
            _ => panic!("not cap"),
        }
    }

    #[test]
    fn parse_info_log_end() {
        assert_eq!(parse_line("info mcu=LPC824 who=0x6a"), Msg::Info("mcu=LPC824 who=0x6a".into()));
        assert_eq!(parse_line("log spurious bytes"), Msg::Log("spurious bytes".into()));
        assert_eq!(parse_line("end caps"), Msg::End("caps".into()));
    }

    #[test]
    fn unrecognized_first_token_becomes_log() {
        assert_eq!(parse_line("garbage here"), Msg::Log("garbage here".into()));
    }

    #[test]
    fn parse_compact_raw_stream() {
        // "tickMs ax ay az gx gy gz t"
        let m = parse_line("3316 15778 1880 4790 3 -372 -79 -1461");
        match m {
            Msg::Tel(t) => {
                assert_eq!(t.ms, 3316);
                assert_eq!(t.xl_mg, Some([15778, 1880, 4790]));
                assert_eq!(t.g_mdps, Some([3, -372, -79]));
                assert_eq!(t.temp_c, Some(-1461.0));
                assert!(t.raw);
            }
            _ => panic!("not tel"),
        }
        // wrong field count stays a log line
        assert!(matches!(parse_line("1 2 3"), Msg::Log(_)));
    }

    #[test]
    fn accepts_crlf() {
        assert_eq!(parse_line("ok reset\r\n"), Msg::Ok("reset".into()));
    }

}
