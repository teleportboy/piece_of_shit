// modbus_runner.rs — Modbus backend entry points: headless `detect` and the
// live TUI loop. Owns a byte-framed transport, runs personality detect, then
// polls (poll_app / poll_boot) and renders the incv3 panel. Half-duplex pacing
// lives in ModbusClient (one request → reply → settle).

use crate::modbus_app::{
    self, boot_hold, detect, poll_app, poll_boot, DeviceMode, ModbusClient, ModbusState,
};
use crate::transport::Transport;
use crate::ui::theme::Theme;
use crate::views;
use anyhow::Result;
use ratatui::layout::Rect;
use ratatui::text::{Line, Span};
use ratatui::widgets::{Block, Borders, Paragraph};
use ratatui::Frame;

/// Default device id to talk to. 33 = Tower, 55 = Platform; 243 = weak broadcast.
/// Broadcast is the safest first contact (any single device on the bus answers).
pub const DEFAULT_ID: u8 = modbus_app::DEV_BROADCAST_WEAK;

/// Headless: connect, detect personality, do a couple of poll rounds, print state.
pub fn run_detect(mut tx: Box<dyn Transport>, id: u8) -> Result<()> {
    tx.connect()?;
    let mut cli = ModbusClient::new(tx.as_mut(), id);
    cli.flush();
    let mode = detect(&mut cli);
    println!("device id={id} mode={}", mode.label());

    let mut st = ModbusState::new();
    st.connected = true;
    st.dev_id = id;
    st.mode = mode;
    match mode {
        DeviceMode::App => {
            poll_app(&mut cli, &mut st);
            println!(
                "version=0x{:04X} angles(0.01°)={:?} deg={:?} temp={:?} raw_g={:?}",
                st.version.unwrap_or(0),
                st.angles_deg_f(),
                st.angle_deg,
                st.temp,
                st.raw_g,
            );
            println!("uuid={}", modbus_app::uuid_hex(&st.uuid));
        }
        DeviceMode::Boot => {
            poll_boot(&mut cli, &mut st);
            println!(
                "version=0x{:04X} status={} uuid={}",
                st.version.unwrap_or(0),
                st.boot_status.map(modbus_app::boot_status_flags).unwrap_or_default(),
                modbus_app::uuid_hex(&st.uuid),
            );
        }
        DeviceMode::Unknown => {
            println!("(no incv3 personality detected — check id/wiring/baud)");
            if let Some(n) = &st.last_note {
                println!("note: {n}");
            }
        }
    }
    Ok(())
}

/// Headless firmware update: connect, ensure the device is in BOOT, read the
/// `.bin` at `path`, and push it via `ModbusClient::flash_app`. Prints progress.
pub fn run_flash(mut tx: Box<dyn Transport>, id: u8, path: &str) -> Result<()> {
    let image = std::fs::read(path)
        .map_err(|e| anyhow::anyhow!("cannot read flash image '{path}': {e}"))?;
    if image.is_empty() {
        anyhow::bail!("flash image '{path}' is empty");
    }
    println!("flash: image '{path}' = {} bytes", image.len());

    tx.connect()?;
    let mut cli = ModbusClient::new(tx.as_mut(), id);
    cli.flush();

    // Confirm the device is actually in the bootloader before touching flash.
    let mode = detect(&mut cli);
    println!("flash: device id={id} mode={}", mode.label());
    match mode {
        DeviceMode::Boot => {}
        DeviceMode::App => anyhow::bail!(
            "device is in APP, not BOOT — hold it in the bootloader first (reset + 'h'/hold, or power-cycle into the loader window)"
        ),
        DeviceMode::Unknown => anyhow::bail!(
            "no incv3 personality detected — check id/wiring/baud before flashing"
        ),
    }

    println!("flash: unlock → set size (erase) → stream → poll status → start app …");
    cli.flash_app(&image)?;
    println!("flash: OK — image written and START_APP issued. The app should now run.");
    Ok(())
}

// ── TUI ──────────────────────────────────────────────────────────────────────

use crossterm::event::{self, Event, KeyCode, KeyEventKind, KeyModifiers};
use crossterm::execute;
use crossterm::terminal::{
    disable_raw_mode, enable_raw_mode, EnterAlternateScreen, LeaveAlternateScreen,
};
use ratatui::backend::CrosstermBackend;
use ratatui::Terminal;
use std::io::stdout;
use std::time::{Duration, Instant};

/// Live Modbus dashboard. Keys: q/Ctrl+C quit; h = hold in bootloader (BOOT);
/// d = re-detect.
pub fn run_tui(mut tx: Box<dyn Transport>, id: u8) -> Result<()> {
    tx.connect()?;
    let theme = if std::env::var_os("NO_COLOR").is_some() {
        Theme::mono()
    } else {
        Theme::default_theme()
    };

    let mut st = ModbusState::new();
    st.connected = tx.is_connected();
    st.dev_id = id;

    // initial detect before entering the alt screen so errors print plainly
    {
        let mut cli = ModbusClient::new(tx.as_mut(), id);
        cli.flush();
        st.mode = detect(&mut cli);
    }

    enable_raw_mode()?;
    let mut out = stdout();
    execute!(out, EnterAlternateScreen)?;
    let mut term = Terminal::new(CrosstermBackend::new(out))?;

    let tick = Duration::from_millis(33);
    let mut running = true;
    let mut last_poll = Instant::now() - Duration::from_secs(1);
    while running {
        // poll the device a few times per second (each round is several paced reads)
        if last_poll.elapsed() >= Duration::from_millis(150) {
            let mut cli = ModbusClient::new(tx.as_mut(), id);
            match st.mode {
                DeviceMode::App => poll_app(&mut cli, &mut st),
                DeviceMode::Boot => poll_boot(&mut cli, &mut st),
                DeviceMode::Unknown => st.mode = detect(&mut cli),
            }
            st.connected = tx.is_connected();
            last_poll = Instant::now();
        }

        term.draw(|f| render_modbus(f, &st, &theme))?;

        if event::poll(tick)? {
            if let Event::Key(k) = event::read()? {
                if k.kind == KeyEventKind::Press {
                    let ctrl_c = k.modifiers.contains(KeyModifiers::CONTROL)
                        && k.code == KeyCode::Char('c');
                    match k.code {
                        _ if ctrl_c => running = false,
                        KeyCode::Char('q') | KeyCode::Esc => running = false,
                        KeyCode::Char('d') => {
                            let mut cli = ModbusClient::new(tx.as_mut(), id);
                            cli.flush();
                            st.mode = detect(&mut cli);
                        }
                        KeyCode::Char('h') => {
                            if st.mode == DeviceMode::Boot {
                                let mut cli = ModbusClient::new(tx.as_mut(), id);
                                match boot_hold(&mut cli) {
                                    Ok(()) => st.last_note = Some("hold: 0x1005=1 (loader timeout off)".into()),
                                    Err(e) => st.last_note = Some(format!("hold failed: {e}")),
                                }
                            } else {
                                st.last_note = Some("hold: только в BOOT".into());
                            }
                        }
                        _ => {}
                    }
                }
            }
        }
    }

    disable_raw_mode()?;
    execute!(term.backend_mut(), LeaveAlternateScreen)?;
    term.show_cursor()?;
    Ok(())
}

fn render_modbus(frame: &mut Frame, st: &ModbusState, theme: &Theme) {
    let area = frame.area();
    let title = format!(
        "incv3 Modbus · id={} · {}  ·  q выход · d детект · h hold(BOOT)",
        st.dev_id,
        st.mode.label()
    );
    let block = Block::default()
        .borders(Borders::ALL)
        .title(title)
        .border_style(theme.border_style());
    let inner = block.inner(area);
    frame.render_widget(block, area);
    if inner.height == 0 || inner.width == 0 {
        return;
    }
    let body = views::panel_incv3(st, theme);
    frame.render_widget(Paragraph::new(body), inner);
    // keep cursor parked out of the way
    let _ = (Span::raw(""), Line::from(""), Rect::default());
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::modbus::{self, crc16};
    use crate::transport::tcp::TcpTransport;
    use std::io::{Read, Write};
    use std::net::TcpListener;

    fn fc03_reply(id: u8, regs: &[u16]) -> Vec<u8> {
        let mut logical = vec![id, modbus::FC_READ_HOLDING, (regs.len() * 2) as u8];
        for &r in regs {
            logical.push((r >> 8) as u8);
            logical.push((r & 0xff) as u8);
        }
        let c = crc16(&logical);
        logical.push((c & 0xff) as u8);
        logical.push((c >> 8) as u8);
        logical
    }

    /// Full pipeline over a real (loopback) TCP byte transport: the fake server
    /// decodes each request and answers, so detect() must report APP.
    #[test]
    fn detect_over_tcp_loopback_reports_app() {
        let listener = TcpListener::bind("127.0.0.1:0").unwrap();
        let addr = listener.local_addr().unwrap().to_string();
        let server = std::thread::spawn(move || {
            let (mut sock, _) = listener.accept().unwrap();
            // Read one FC03 request (8 bytes: id,func,addr_hi,addr_lo,cnt_hi,cnt_lo,crc_lo,crc_hi)
            let mut req = [0u8; 8];
            sock.read_exact(&mut req).unwrap();
            // Verify it's a read of APP_REG_VERSION and reply with the magic word.
            assert_eq!(req[1], modbus::FC_READ_HOLDING);
            let addr = ((req[2] as u16) << 8) | req[3] as u16;
            assert_eq!(addr, super::super::modbus_app::APP_REG_VERSION);
            sock.write_all(&fc03_reply(req[0], &[super::super::modbus_app::APP_VERSION_MAGIC]))
                .unwrap();
        });

        let mut tx = TcpTransport::new_bytes(addr);
        tx.connect().unwrap();
        let mut cli = ModbusClient::new(&mut tx, 0x21);
        cli.flush();
        assert_eq!(detect(&mut cli), DeviceMode::App);
        server.join().unwrap();
    }

    /// The panel renders without panicking for each device mode.
    #[test]
    fn panel_renders_all_modes() {
        let theme = Theme::default_theme();
        for mode in [DeviceMode::Unknown, DeviceMode::App, DeviceMode::Boot] {
            let mut st = ModbusState::new();
            st.mode = mode;
            st.connected = true;
            st.angle001 = Some([123, -45, 6789]);
            st.temp = Some(25);
            st.raw_g = Some([1, 2, 3, 4]);
            st.version = Some(0xdbb2);
            st.uuid = vec![0x1234, 0xABCD];
            st.boot_status = Some(0x21);
            let lines = views::panel_incv3(&st, &theme);
            assert!(!lines.is_empty());
        }
    }
}
