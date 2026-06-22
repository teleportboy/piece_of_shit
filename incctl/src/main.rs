mod app;
mod catalog;
mod proto;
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

/// Parse argv (without the program name).
/// `--tcp host:port` | `--serial /dev/ttyUSB0 115200`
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
        other => bail!("usage: incctl --tcp host:port | --serial dev baud (got {other:?})"),
    }
}

fn make_transport(args: &Args) -> Box<dyn transport::Transport> {
    match args {
        Args::Tcp(addr) => Box::new(transport::tcp::TcpTransport::new(addr.clone())),
        Args::Serial { dev, baud } => {
            Box::new(transport::serial::SerialTransport::new(dev.clone(), *baud))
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

fn main() -> Result<()> {
    let argv: Vec<String> = std::env::args().skip(1).collect();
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
}
