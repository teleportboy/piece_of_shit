mod angles;
mod app;
mod catalog;
mod modbus;
mod modbus_app;
mod modbus_runner;
mod proto;
mod recorder;
mod state;
mod transport;
mod ui;
mod views;

use anyhow::{bail, Result};

#[derive(Debug, PartialEq, Eq)]
pub enum Args {
    Tcp(String),
    Serial { dev: String, baud: u32 },
}

/// Wire backend: the original text line-protocol, or incv3 Modbus (binary).
#[derive(Debug, PartialEq, Eq, Clone, Copy)]
pub enum Proto {
    Text,
    Modbus,
}

/// Parse argv (without the program name). The connection selector comes first:
///   `--tcp host:port` | `--serial /dev/ttyUSB0 115200`
/// `--proto`/`--id` are parsed separately by `parse_opts` (they may appear anywhere).
pub fn parse_args(args: Vec<String>) -> Result<Args> {
    let mut it = args.into_iter();
    match it.next().as_deref() {
        Some("--tcp") => {
            let hp = it.next().ok_or_else(|| anyhow::anyhow!("--tcp needs host:port"))?;
            if !hp.contains(':') {
                bail!("--tcp expects host:port, got '{hp}'");
            }
            Ok(Args::Tcp(hp))
        }
        Some("--serial") => {
            let dev = it.next().ok_or_else(|| anyhow::anyhow!("--serial needs device"))?;
            let baud: u32 = it
                .next()
                .ok_or_else(|| anyhow::anyhow!("--serial needs baud"))?
                .parse()?;
            Ok(Args::Serial { dev, baud })
        }
        other => bail!("usage: incctl [--proto text|modbus] [--id N] --tcp host:port | --serial dev baud (got {other:?})"),
    }
}

/// Extract `--proto text|modbus` (default text) and `--id N` (default broadcast)
/// from anywhere in argv, returning the remaining argv for `parse_args`.
pub fn parse_opts(argv: &[String]) -> Result<(Proto, u8, Vec<String>)> {
    let mut proto = Proto::Text;
    let mut id = modbus_runner::DEFAULT_ID;
    let mut rest = Vec::new();
    let mut i = 0;
    while i < argv.len() {
        match argv[i].as_str() {
            "--proto" => {
                let v = argv.get(i + 1).ok_or_else(|| anyhow::anyhow!("--proto needs text|modbus"))?;
                proto = match v.as_str() {
                    "text" => Proto::Text,
                    "modbus" => Proto::Modbus,
                    other => bail!("--proto expects text|modbus, got '{other}'"),
                };
                i += 2;
            }
            "--id" => {
                let v = argv.get(i + 1).ok_or_else(|| anyhow::anyhow!("--id needs a number"))?;
                id = v.parse().map_err(|_| anyhow::anyhow!("--id: bad number '{v}'"))?;
                i += 2;
            }
            other => {
                rest.push(other.to_string());
                i += 1;
            }
        }
    }
    Ok((proto, id, rest))
}

fn make_transport(args: &Args) -> Box<dyn transport::Transport> {
    match args {
        Args::Tcp(addr) => Box::new(transport::tcp::TcpTransport::new(addr.clone())),
        Args::Serial { dev, baud } => {
            Box::new(transport::serial::SerialTransport::new(dev.clone(), *baud))
        }
    }
}

/// Byte-framed transport for the Modbus backend (raw bytes, no line mangling).
fn make_byte_transport(args: &Args) -> Box<dyn transport::Transport> {
    match args {
        Args::Tcp(addr) => Box::new(transport::tcp::TcpTransport::new_bytes(addr.clone())),
        Args::Serial { dev, baud } => {
            Box::new(transport::serial::SerialTransport::new_bytes(dev.clone(), *baud))
        }
    }
}

/// Drain readable lines for `ms`, printing recognized non-Tel/Log messages
/// (and at most 2 telemetry lines so streams are visibly confirmed but not spammy).
fn pump(tx: &mut dyn transport::Transport, ms: u64) -> Result<()> {
    use std::time::{Duration, Instant};
    let end = Instant::now() + Duration::from_millis(ms);
    let mut tel = 0;
    while Instant::now() < end {
        match tx.read_line()? {
            Some(l) => {
                let m = proto::parse_line(&l);
                match &m {
                    proto::Msg::Log(_) => {}
                    proto::Msg::Tel(_) => {
                        if tel < 2 {
                            println!("      {m:?}");
                            tel += 1;
                        }
                    }
                    _ => println!("      {m:?}"),
                }
            }
            None => std::thread::sleep(Duration::from_millis(8)),
        }
    }
    Ok(())
}

/// Headless A-to-Z command test: for each `;`-separated entry, resolve it through
/// the REAL catalog (so `/commands` are exercised exactly as the TUI does),
/// mimic the dispatch (`wire; view X` -> send only the wire part), stop any stream
/// between commands (clean half-duplex), and print the parsed responses.
fn run_probe(args: &Args, cmds: &str) -> Result<()> {
    use crate::catalog::{self, CompositeKind, Resolved};
    use std::time::{Duration, Instant};
    let mut tx = make_transport(args);
    tx.connect()?;
    pump(tx.as_mut(), 300)?; // initial drain

    for c in cmds.split(';').map(str::trim).filter(|s| !s.is_empty()) {
        println!("> {c}");

        // Robustly stop any active stream and drain to a quiet bus: nudge "stream off"
        // whenever a telemetry line appears (collisions can swallow a single stop), and
        // break once the bus has been silent for 300 ms (device stopped + buffer drained).
        tx.write_line("stream off")?;
        let stop_deadline = Instant::now() + Duration::from_millis(2500);
        let mut last_rx = Instant::now();
        while Instant::now() < stop_deadline {
            match tx.read_line()? {
                Some(l) => {
                    last_rx = Instant::now();
                    if matches!(proto::parse_line(&l), proto::Msg::Tel(_)) {
                        tx.write_line("stream off")?;
                    }
                }
                None => {
                    if last_rx.elapsed() >= Duration::from_millis(300) {
                        break;
                    }
                    std::thread::sleep(Duration::from_millis(8));
                }
            }
        }

        // resolve /commands exactly like the TUI; raw commands pass through
        let mut wire: Vec<String> = Vec::new();
        if c.starts_with('/') {
            match catalog::resolve(c) {
                Ok(Resolved::Cmds(v)) => wire = v,
                Ok(Resolved::Composite(k)) => {
                    println!("   [CLI composite: {k:?}]");
                    match k {
                        CompositeKind::Angles => wire.push("stream on".into()),
                        CompositeKind::Watch(a) => wire.push(format!("reg get 0x{a:02X}")),
                        CompositeKind::Zero => println!("   (zero needs live telemetry — CLI-side)"),
                        _ => {}
                    }
                }
                Err(err) => println!("   [resolve error: {err}]"),
            }
        } else {
            wire.push(c.to_string());
        }

        for w in &wire {
            let send = w.split("; view ").next().unwrap_or(w);
            if send.starts_with("view ") {
                continue; // CLI-local view switch, no wire traffic
            }
            if send != c {
                println!("   -> {send}");
            }
            tx.write_line(send)?;
            pump(tx.as_mut(), 700)?;
        }
    }
    let _ = tx.write_line("stream off");
    Ok(())
}

/// Remove `--flag value` (or bare `--flag`) from argv, returning the value if any.
fn take_opt(rest: &mut Vec<String>, flag: &str) -> Option<String> {
    let p = rest.iter().position(|a| a == flag)?;
    let has_val = p + 1 < rest.len() && !rest[p + 1].starts_with("--");
    if has_val {
        let v = rest[p + 1].clone();
        rest.drain(p..=p + 1);
        Some(v)
    } else {
        rest.remove(p);
        None
    }
}

/// SMOOTH byte (80/A0/C0/E0) or enum (0..3) -> xl.hpcf (LPF2 cutoff selector).
fn smooth_to_hpcf(s: &str) -> Option<u32> {
    match s.trim_start_matches("0x").trim_start_matches("0X").to_uppercase().as_str() {
        "80" | "0" => Some(0), // ODR/50
        "A0" | "1" => Some(1), // ODR/100
        "C0" | "2" => Some(2), // ODR/9
        "E0" | "3" => Some(3), // ODR/400
        _ => None,
    }
}

/// Stop any active stream and wait for a quiet half-duplex bus (silent 300 ms),
/// nudging "stream off" whenever a telemetry line still appears (collisions can
/// swallow a single stop). Required before sending commands cleanly.
fn stop_stream_quiet(tx: &mut dyn transport::Transport) -> Result<()> {
    use std::time::{Duration, Instant};
    tx.write_line("stream off")?;
    let deadline = Instant::now() + Duration::from_millis(2500);
    let mut last_rx = Instant::now();
    while Instant::now() < deadline {
        match tx.read_line()? {
            Some(l) => {
                last_rx = Instant::now();
                if matches!(proto::parse_line(&l), proto::Msg::Tel(_)) {
                    tx.write_line("stream off")?;
                }
            }
            None => {
                if last_rx.elapsed() >= Duration::from_millis(300) {
                    break;
                }
                std::thread::sleep(Duration::from_millis(8));
            }
        }
    }
    Ok(())
}

/// Headless scenario capture: configure ODR/SMOOTH, start `stream <hz> compact`,
/// record the raw stream to <base>.txt + <base>.csv (with 3 angle columns) for
/// `secs` seconds, then stop. For scripted data collection by the intern.
fn run_record(args: &Args, name: &str, odr: Option<&str>, smooth: Option<&str>, secs: f64) -> Result<()> {
    use crate::recorder::Recorder;
    use std::time::{Duration, Instant};

    let mut tx = make_transport(args);
    tx.connect()?;
    pump(tx.as_mut(), 300)?; // drain banner / residue
    stop_stream_quiet(tx.as_mut())?; // quiet bus so setup commands land cleanly

    // configure the sensor: ODR (accel+gyro) and SMOOTH (LPF2 cutoff)
    let mut setup: Vec<String> = Vec::new();
    if let Some(o) = odr {
        setup.push(format!("set xl.odr {o}"));
        setup.push(format!("set g.odr {o}"));
    }
    if let Some(s) = smooth {
        setup.push("set xl.lpf2 1".to_string());
        if let Some(h) = smooth_to_hpcf(s) {
            setup.push(format!("set xl.hpcf {h}"));
        }
    }
    for cmd in &setup {
        println!("   {cmd}");
        tx.write_line(cmd)?;
        pump(tx.as_mut(), 200)?;
    }

    // stream rate = ODR (each emit is a fresh sample); default 104 Hz
    let hz: u32 = odr.and_then(|s| s.parse().ok()).unwrap_or(104);

    // file base: data/ODR_<odr>_SMOOTH_<smooth>/<name> when both given (the matrix layout)
    let base = if name.contains('/') {
        name.to_string()
    } else if let (Some(o), Some(s)) = (odr, smooth) {
        let s = s.trim_start_matches("0x").trim_start_matches("0X").to_uppercase();
        format!("data/ODR_{o}_SMOOTH_{s}/{name}")
    } else {
        format!("data/{name}")
    };

    let mut rec = Recorder::create(&base, 250)?;
    println!("recording → {base}.txt + {base}.csv   ({hz} Hz compact, {secs:.0}s)");

    tx.write_line(&format!("stream {hz} compact"))?;
    let end = Instant::now() + Duration::from_secs_f64(secs);
    while Instant::now() < end {
        match tx.read_line()? {
            Some(l) => {
                if let proto::Msg::Tel(t) = proto::parse_line(&l) {
                    if t.raw {
                        let _ = rec.write(&t, &l);
                    }
                }
            }
            None => std::thread::sleep(Duration::from_millis(2)),
        }
    }
    let _ = tx.write_line("stream off");
    rec.flush()?;
    println!("готово: {} строк → {base}.{{txt,csv}}", rec.rows());
    Ok(())
}

fn main() -> Result<()> {
    let mut argv: Vec<String> = std::env::args().skip(1).collect();

    // `--detect` (Modbus): connect, probe BOOT/APP personality, print, exit.
    let detect_only = argv.iter().any(|a| a == "--detect");
    argv.retain(|a| a != "--detect");

    // Pull --proto / --id out first; the remainder is the connection selector.
    let (proto, id, argv) = parse_opts(&argv)?;

    // ── Modbus backend ─────────────────────────────────────────────────────────
    if proto == Proto::Modbus {
        // `--flash <path.bin>` (headless): push a new app image to the bootloader.
        if let Some(pos) = argv.iter().position(|a| a == "--flash") {
            let path = argv
                .get(pos + 1)
                .cloned()
                .ok_or_else(|| anyhow::anyhow!("--flash needs a path to a .bin image"))?;
            let mut rest = argv.clone();
            rest.drain(pos..=pos + 1); // strip "--flash <path>"
            let args = parse_args(rest)?;
            let tx = make_byte_transport(&args);
            return modbus_runner::run_flash(tx, id, &path);
        }
        let args = parse_args(argv)?;
        let tx = make_byte_transport(&args);
        if detect_only {
            return modbus_runner::run_detect(tx, id);
        }
        return modbus_runner::run_tui(tx, id);
    }

    // ── Text backend (original) ────────────────────────────────────────────────
    // `--record <name> [--odr N] [--smooth 80|A0|C0|E0] [--secs N]` headless capture.
    if argv.iter().any(|a| a == "--record") {
        let mut rest = argv.clone();
        let name = take_opt(&mut rest, "--record")
            .ok_or_else(|| anyhow::anyhow!("--record <name> [--odr N] [--smooth C0] [--secs N]"))?;
        let odr = take_opt(&mut rest, "--odr");
        let smooth = take_opt(&mut rest, "--smooth");
        let secs = take_opt(&mut rest, "--secs")
            .and_then(|s| s.parse::<f64>().ok())
            .unwrap_or(10.0);
        let args = parse_args(rest)?;
        return run_record(&args, &name, odr.as_deref(), smooth.as_deref(), secs);
    }
    // `--probe "cmd1; cmd2"` runs a headless paced validation and exits.
    if let Some(pos) = argv.iter().position(|a| a == "--probe") {
        let cmds = argv.get(pos + 1).cloned().unwrap_or_default();
        let rest: Vec<String> = argv[..pos].to_vec();
        let args = parse_args(rest)?;
        return run_probe(&args, &cmds);
    }
    // `--polltest` connects and polls headlessly, printing telemetry state (diagnostic).
    if let Some(pos) = argv.iter().position(|a| a == "--polltest") {
        let rest: Vec<String> = argv[..pos].to_vec();
        let args = parse_args(rest)?;
        return app::App::new(make_transport(&args)).poll_diag(5);
    }
    let args = parse_args(argv)?;
    let a = app::App::new(make_transport(&args));
    a.run(&args)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parses_tcp() {
        let a = parse_args(vec!["--tcp".into(), "10.11.12.19:20003".into()]).unwrap();
        assert_eq!(a, Args::Tcp("10.11.12.19:20003".into()));
    }

    #[test]
    fn parses_serial() {
        let a = parse_args(vec!["--serial".into(), "/dev/ttyUSB0".into(), "115200".into()]).unwrap();
        assert_eq!(a, Args::Serial { dev: "/dev/ttyUSB0".into(), baud: 115200 });
    }

    #[test]
    fn rejects_tcp_without_colon() {
        assert!(parse_args(vec!["--tcp".into(), "nohost".into()]).is_err());
    }

    fn argv(s: &[&str]) -> Vec<String> {
        s.iter().map(|x| x.to_string()).collect()
    }

    #[test]
    fn parse_opts_defaults_to_text() {
        let (p, id, rest) = parse_opts(&argv(&["--tcp", "10.11.12.19:20003"])).unwrap();
        assert_eq!(p, Proto::Text);
        assert_eq!(id, modbus_runner::DEFAULT_ID);
        assert_eq!(rest, vec!["--tcp".to_string(), "10.11.12.19:20003".to_string()]);
    }

    #[test]
    fn parse_opts_extracts_modbus_and_id() {
        let (p, id, rest) =
            parse_opts(&argv(&["--proto", "modbus", "--id", "33", "--tcp", "10.11.12.19:20003"]))
                .unwrap();
        assert_eq!(p, Proto::Modbus);
        assert_eq!(id, 33);
        // --proto/--id stripped; connection selector remains for parse_args
        assert_eq!(rest, vec!["--tcp".to_string(), "10.11.12.19:20003".to_string()]);
        assert_eq!(parse_args(rest).unwrap(), Args::Tcp("10.11.12.19:20003".into()));
    }

    #[test]
    fn parse_opts_rejects_bad_proto() {
        assert!(parse_opts(&argv(&["--proto", "xyz", "--tcp", "h:1"])).is_err());
    }
}
