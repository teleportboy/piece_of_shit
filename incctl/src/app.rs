// app.rs — crossterm event loop + App. Dashboard polls `read` (request/response,
// collision-free on half-duplex); settings are paced commands; live panels show the
// latest telemetry. Stream verbs are intercepted into poll control.

use crate::angles::AngleEngine;
use crate::catalog::{self, CompositeKind, Resolved};
use crate::proto::{self, Msg};
use crate::state::AppState;
use crate::transport::Transport;
use crate::ui::theme::Theme;
use crate::ui::{render, InputState};
use crate::recorder::Recorder;
use crate::views;
use anyhow::Result;
use ratatui::text::{Line, Span};
use std::collections::VecDeque;
use std::time::{Duration, Instant};

pub struct App {
    pub state: AppState,
    pub input: InputState,
    pub theme: Theme,
    pub tx: Box<dyn Transport>,
    pub recorder: Option<Recorder>,
    /// движок 3 углов для живых панелей (тот же расчёт, что в .csv); comp интегрирует
    /// гиро по времени, поэтому состояние живёт здесь и кормится на каждый сэмпл.
    angle_engine: AngleEngine,
    pub view: String,
    pub running: bool,
    // request/response pump
    polling: bool,
    awaiting: bool,
    awaiting_end: Option<String>,
    last_req: Instant,
    last_rx: Instant,
    last_tel_at: Instant,
    pending: VecDeque<String>,
    // connect-time config query
    init_queue: VecDeque<String>,
    last_init: Instant,
    init_rounds_left: u8,
}

/// Quiet gap (ms) required on the half-duplex bus before transmitting the next request.
const SETTLE_MS: u64 = 35;

/// Multi-line responses end with `end <tag>`; single-line ones don't.
fn multiline_end_tag(cmd: &str) -> Option<String> {
    match cmd.split_whitespace().next() {
        Some("info") => Some("info".into()),
        Some("caps") => Some("caps".into()),
        Some("dump") => Some("dump".into()),
        _ => None,
    }
}

impl App {
    pub fn new(tx: Box<dyn Transport>) -> Self {
        Self {
            state: AppState::new(),
            input: InputState::new(),
            theme: if std::env::var_os("NO_COLOR").is_some() {
                Theme::mono()
            } else {
                Theme::default_theme()
            },
            tx,
            recorder: None,
            angle_engine: AngleEngine::new(0.98, 250),
            view: "accel".to_string(),
            running: true,
            polling: true,
            awaiting: false,
            awaiting_end: None,
            last_req: Instant::now(),
            last_rx: Instant::now() - Duration::from_secs(1),
            last_tel_at: Instant::now(),
            pending: VecDeque::new(),
            init_queue: VecDeque::new(),
            last_init: Instant::now(),
            init_rounds_left: 6,
        }
    }

    fn echo(&mut self, text: String) {
        self.state
            .push_output(Line::from(Span::styled(text, self.theme.dim_style())));
    }

    fn clear_input(&mut self) {
        self.input.buffer.clear();
        self.input.cursor = 0;
        self.input.sel = 0;
    }

    /// Turn one primitive command line into pump work. Stream verbs become poll
    /// control (the dashboard already polls `read`); `view X` sets the focus; every
    /// other command is queued for paced request/response.
    fn dispatch(&mut self, cmd: &str) -> Result<()> {
        let (wire, view) = match cmd.split_once("; view ") {
            Some((w, v)) => (w.trim(), Some(v.trim().to_string())),
            None => (cmd, None),
        };
        if let Some(v) = view {
            self.view = v;
        }
        if let Some(rest) = wire.strip_prefix("stream") {
            self.polling = rest.trim() != "off"; // stream on/raw/<hz> -> poll on; stream off -> pause
            return Ok(());
        }
        if wire == "view" || wire.starts_with("view ") {
            return Ok(());
        }
        self.pending.push_back(wire.to_string());
        Ok(())
    }

    /// Resolve a full input line (a `/command` or a raw wire command) into work.
    fn run_input(&mut self, input: String) -> Result<()> {
        self.echo(format!("\u{203a} {input}"));
        if input.starts_with('/') {
            match catalog::resolve(&input) {
                Ok(Resolved::Cmds(cmds)) => {
                    for c in cmds {
                        self.dispatch(&c)?;
                    }
                }
                Ok(Resolved::Composite(k)) => self.handle_composite(k)?,
                Err(e) => self.state.history.push(format!("{e}")),
            }
        } else {
            self.dispatch(&input)?; // raw wire command
        }
        Ok(())
    }

    /// Enter behavior for the command browser:
    /// • args typed + exact command  -> run `/<cmd> <args>`
    /// • args typed, not a command    -> raw wire passthrough (power user)
    /// • no args, command needs args  -> autocomplete the name and wait for args
    /// • no args, command takes none  -> run it (menu activation of the highlighted cmd)
    pub fn submit(&mut self) -> Result<()> {
        let buf = self.input.buffer.clone();
        let head = self.input.head().trim_start_matches('/').to_string();
        let args = self.input.args_str();
        let explicit_slash = buf.starts_with('/');
        let sel = self.input.selected_command();
        let exact = sel.filter(|c| c.name.trim_start_matches('/').eq_ignore_ascii_case(&head));

        // RUN mode: the buffer head IS exactly a command name.
        if let Some(c) = exact {
            if c.args.is_empty() {
                if !args.is_empty() {
                    self.state
                        .history
                        .push(format!("{} не принимает аргументы", c.name));
                }
                self.run_input(c.name.to_string())?;
                self.clear_input();
            } else if !args.is_empty() {
                self.run_input(format!("{} {}", c.name, args).trim().to_string())?;
                self.clear_input();
            } else if c.args.starts_with('[') {
                // OPTIONAL args ("[...]") and none given -> run with the command's defaults
                self.run_input(c.name.to_string())?;
                self.clear_input();
            } else {
                // REQUIRED args ("<...>") and none given -> show usage, keep waiting
                self.echo(format!(
                    "использование: {} {}",
                    c.name.trim_start_matches('/'),
                    c.args
                ));
            }
            return Ok(());
        }

        // SELECT mode: Enter on a highlighted command drops its name into the input
        // (the user then types arguments and presses Enter again to run it).
        if args.is_empty() {
            if let Some(c) = sel {
                let name = c.name.trim_start_matches('/');
                self.input.buffer = if c.args.is_empty() {
                    name.to_string()
                } else {
                    format!("{name} ")
                };
                self.input.cursor = self.input.buffer.len();
                self.input.sel = self.input.best_index();
                return Ok(());
            }
        }

        // no command matched: explicit /command, raw multi-token wire line, or a hint
        if buf.trim().is_empty() {
            return Ok(());
        }
        if explicit_slash || buf.contains(char::is_whitespace) {
            self.run_input(buf)?;
        } else {
            self.state.history.push(format!("нет команды: {head}"));
        }
        self.clear_input();
        Ok(())
    }

    /// Move the grid selection. Up/Down jump between semantic groups, Left/Right move
    /// within the flat command order (wrapping across group boundaries).
    fn nav(&mut self, code: KeyCode) {
        let groups = self.input.groups();
        let lens: Vec<usize> = groups.iter().map(|(_, c)| c.len()).collect();
        let n: usize = lens.iter().sum();
        if n == 0 {
            return;
        }
        let mut starts = Vec::with_capacity(lens.len());
        let mut acc = 0;
        for l in &lens {
            starts.push(acc);
            acc += l;
        }
        let sel = self.input.sel.min(n - 1);
        let mut g = 0;
        while g + 1 < lens.len() && sel >= starts[g + 1] {
            g += 1;
        }
        let offset = sel - starts[g];
        self.input.sel = match code {
            KeyCode::Right => (sel + 1).min(n - 1),
            KeyCode::Left => sel.saturating_sub(1),
            KeyCode::Down if g + 1 < lens.len() => starts[g + 1] + offset.min(lens[g + 1] - 1),
            KeyCode::Up if g > 0 => starts[g - 1] + offset.min(lens[g - 1] - 1),
            _ => sel,
        };
    }

    fn handle_composite(&mut self, k: CompositeKind) -> Result<()> {
        match k {
            CompositeKind::Quit => self.running = false,
            CompositeKind::Disconnect => {
                self.state.connected = false;
                self.polling = false;
            }
            CompositeKind::Connect(host) => {
                if let Some(h) = host {
                    self.echo(format!("(reconnecting current transport; per-host '{h}' not supported)"));
                }
                self.tx.connect()?;
                self.state.connected = self.tx.is_connected();
                self.polling = true;
            }
            CompositeKind::Angles => {
                self.polling = true;
                self.view = "angles".to_string();
            }
            CompositeKind::Zero => {
                if let Some(t) = &self.state.last_tel {
                    if let Some([x, y, z]) = t.xl_mg {
                        self.pending.push_back(format!("set offset.x {x}"));
                        self.pending.push_back(format!("set offset.y {y}"));
                        self.pending.push_back(format!("set offset.z {z}"));
                        // заодно перекалибровать gyro bias по текущему покою (для comp-угла)
                        self.angle_engine.calibrate_gyro(40);
                        self.echo("zero: положение принято за 0 + калибрую gyro bias (покой)".into());
                    }
                } else {
                    self.state.history.push("zero: нет данных (датчик не отвечает)".into());
                }
            }
            CompositeKind::RecordStart(name) => {
                let g_fs = self
                    .state
                    .config
                    .get("g.fs")
                    .and_then(|v| v.parse::<u32>().ok())
                    .unwrap_or(250);
                let base = if name.contains('/') { name.clone() } else { format!("data/{name}") };
                match Recorder::create(&base, g_fs) {
                    Ok(r) => {
                        self.state.history.push(format!("запись → {base}.{{txt,csv}}"));
                        self.echo(format!(
                            "recording → {base}.txt + {base}.csv  (углы: accel12/accel16/+gyro)"
                        ));
                        self.recorder = Some(r);
                    }
                    Err(e) => self.echo(format!("не открыть {base}: {e}")),
                }
            }
            CompositeKind::RecordStop => {
                if let Some(mut r) = self.recorder.take() {
                    let _ = r.flush();
                    self.echo(format!(
                        "запись остановлена: {} строк → {}.{{txt,csv}}",
                        r.rows(),
                        r.base()
                    ));
                } else {
                    self.echo("запись не велась".into());
                }
            }
            CompositeKind::Watch(addr) => {
                self.pending.push_back(format!("reg get 0x{addr:02X}"));
            }
            CompositeKind::Help(which) => {
                let found = which
                    .as_deref()
                    .and_then(|w| catalog::find(&format!("/{}", w.trim_start_matches('/'))));
                match found {
                    Some(c) => {
                        self.echo(format!("{} {}", c.name, c.args));
                        self.echo(format!("   {} — {}", c.desc, c.hint));
                    }
                    None => {
                        self.echo("Жми  /  — палитра со всеми командами (↑↓ выбор, Enter применить).".to_string());
                        self.echo("/help <команда> — детали по команде (напр. /help rate).".to_string());
                    }
                }
            }
        }
        Ok(())
    }

    pub fn drain_transport(&mut self) {
        while let Ok(Some(line)) = self.tx.read_line() {
            self.last_rx = Instant::now(); // any byte = bus is active; gate the next TX on quiet
            let msg = proto::parse_line(&line);
            // request complete -> allow the next request
            match (&self.awaiting_end, &msg) {
                (Some(tag), Msg::End(e)) if e == tag => {
                    self.awaiting = false;
                    self.awaiting_end = None;
                }
                (None, Msg::Tel(_))
                | (None, Msg::Ok(_))
                | (None, Msg::Err(_))
                | (None, Msg::Val { .. })
                | (None, Msg::Reg { .. }) => self.awaiting = false,
                _ => {}
            }
            // telemetry feeds the live panels (state.last_tel), not the scrollback
            match &msg {
                Msg::Tel(t) => {
                    self.last_tel_at = Instant::now();
                    if let Some(r) = self.recorder.as_mut() {
                        let _ = r.write(t, &line);
                    }
                    // те же 3 угла, что идут в .csv -> в панель «углы»
                    if let Some(a) = self.angle_engine.feed(t) {
                        self.state.last_angles = Some(a);
                    }
                }
                _ => self.render_msg(&msg),
            }
            self.state.apply(msg);
        }
    }

    fn render_msg(&mut self, msg: &Msg) {
        let line = match msg {
            Msg::Reg { addr, val, name } => views::fmt_reg(*addr, *val, name, false, &self.theme),
            Msg::Evt(e) => Line::from(Span::styled(
                format!("evt {} ms={}", e.kind, e.ms),
                self.theme.evt_style(),
            )),
            Msg::Err(s) => Line::from(Span::styled(format!("err {s}"), self.theme.err_style())),
            Msg::Ok(s) => Line::from(Span::styled(format!("ok {s}"), self.theme.ok_style())),
            Msg::Val { name, value, .. } => Line::from(Span::styled(
                format!("{name}={value}"),
                self.theme.value_style(),
            )),
            Msg::Cap(c) => Line::from(Span::styled(format!("cap {}", c.name), self.theme.dim_style())),
            Msg::Info(s) => Line::from(Span::styled(s.clone(), self.theme.dim_style())),
            // tel -> panels; end -> housekeeping; log -> unrecognized (RS485 idle noise) -> drop
            Msg::Tel(_) | Msg::End(_) | Msg::Log(_) => return,
        };
        self.state.push_output(line);
    }

    /// Pick and send the next request when the bus is free.
    fn pump(&mut self) {
        if self.awaiting {
            if self.last_req.elapsed() >= Duration::from_millis(250) {
                self.awaiting = false; // reply lost -> retry
                self.awaiting_end = None;
            }
            return;
        }
        // Half-duplex settle: don't transmit until the line has been quiet for a beat,
        // so the next request can't collide with the device's trailing bytes / its RS485
        // direction flipping back to RX. (This is what made the panels freeze.)
        if self.last_rx.elapsed() < Duration::from_millis(SETTLE_MS) {
            return;
        }
        let next = self
            .pending
            .pop_front()
            .or_else(|| self.init_queue.pop_front())
            .or_else(|| {
                if self.polling && self.state.connected {
                    Some("read".to_string())
                } else {
                    None
                }
            });
        if let Some(cmd) = next {
            let _ = self.tx.write_line(&cmd);
            self.awaiting = true;
            self.awaiting_end = multiline_end_tag(&cmd);
            self.last_req = Instant::now();
        }
    }

    /// If telemetry stalls while we believe we're polling a connected device, the bus
    /// has desynced (or the connection went stale) — reconnect, flush, and reset the pump.
    fn telemetry_watchdog(&mut self) {
        if self.polling
            && self.state.connected
            && self.last_tel_at.elapsed() >= Duration::from_millis(2500)
        {
            let _ = self.tx.connect();
            self.state.connected = self.tx.is_connected();
            self.flush_bus(200);
            self.awaiting = false;
            self.awaiting_end = None;
            self.last_tel_at = Instant::now(); // back off before trying again
        }
    }

    /// Re-query config fields lost to bus noise so the status bar self-heals.
    fn config_self_heal(&mut self) {
        if self.init_queue.is_empty()
            && self.init_rounds_left > 0
            && self.last_init.elapsed() >= Duration::from_millis(500)
        {
            let missing: Vec<String> = ["xl.odr", "xl.fs", "xl.mode", "xl.lpf2", "g.odr", "g.fs", "g.mode"]
                .into_iter()
                .filter(|k| !self.state.config.contains_key(*k))
                .map(|k| format!("get {k}"))
                .collect();
            if missing.is_empty() {
                self.init_rounds_left = 0;
            } else {
                for q in missing {
                    self.init_queue.push_back(q);
                }
                self.init_rounds_left -= 1;
            }
            self.last_init = Instant::now();
        }
    }
}

// ── terminal run loop ─────────────────────────────────────────────────────────

use crossterm::event::{self, Event, KeyCode, KeyEvent, KeyEventKind, KeyModifiers};
use crossterm::execute;
use crossterm::terminal::{
    disable_raw_mode, enable_raw_mode, EnterAlternateScreen, LeaveAlternateScreen,
};
use ratatui::backend::CrosstermBackend;
use ratatui::Terminal;
use std::io::stdout;

impl App {
    fn on_key(&mut self, k: KeyEvent) -> Result<()> {
        // Ctrl+C always quits.
        if k.modifiers.contains(KeyModifiers::CONTROL) && k.code == KeyCode::Char('c') {
            self.running = false;
            return Ok(());
        }
        match k.code {
            KeyCode::Enter => self.submit()?,
            KeyCode::Esc => self.clear_input(), // ESC clears the input (does NOT quit)
            KeyCode::Char(c) => {
                self.input.buffer.push(c);
                self.input.cursor = self.input.buffer.len();
                self.input.sel = self.input.best_index(); // filter changed -> auto-select best
            }
            KeyCode::Backspace => {
                self.input.buffer.pop();
                self.input.cursor = self.input.buffer.len();
                self.input.sel = self.input.best_index();
            }
            // grid navigation: Up/Down between semantic groups, Left/Right within order
            KeyCode::Up | KeyCode::Down | KeyCode::Left | KeyCode::Right => self.nav(k.code),
            _ => {}
        }
        Ok(())
    }

    /// Flush stale buffered bytes for `ms` after connecting so the first request starts
    /// on a quiet bus (half-duplex: a dirty start can trigger a collision death-spiral).
    fn flush_bus(&mut self, ms: u64) {
        let end = Instant::now() + Duration::from_millis(ms);
        while Instant::now() < end {
            if matches!(self.tx.read_line(), Ok(Some(_))) {
                continue;
            }
            std::thread::sleep(Duration::from_millis(5));
        }
        self.last_rx = Instant::now() - Duration::from_secs(1); // allow an immediate first TX
    }

    pub fn run(mut self, _args: &crate::Args) -> Result<()> {
        self.tx.connect()?;
        self.state.connected = self.tx.is_connected();
        self.flush_bus(300);
        for q in [
            "stream off", // погасить чужой непрерывный стрим -> чистый read-поллинг без коллизий
            "ping",
            "get xl.odr",
            "get xl.fs",
            "get xl.mode",
            "get xl.lpf2",
            "get g.odr",
            "get g.fs",
            "get g.mode",
        ] {
            self.init_queue.push_back(q.to_string());
        }
        // авто-обнуление gyro bias по первым ~40 сэмплам (датчик в покое при старте) —
        // чтобы живой comp-угол не уползал от некалиброванного нуля гироскопа.
        self.angle_engine.calibrate_gyro(40);

        enable_raw_mode()?;
        let mut out = stdout();
        execute!(out, EnterAlternateScreen)?;
        let mut term = Terminal::new(CrosstermBackend::new(out))?;

        let tick = Duration::from_millis(33); // ~30 Hz render
        while self.running {
            self.drain_transport();
            self.pump();
            self.config_self_heal();
            self.telemetry_watchdog();
            term.draw(|f| render(f, &self.state, &self.input, &self.theme))?;
            if event::poll(tick)? {
                if let Event::Key(k) = event::read()? {
                    if k.kind == KeyEventKind::Press {
                        self.on_key(k)?;
                    }
                }
            }
        }

        disable_raw_mode()?;
        execute!(term.backend_mut(), LeaveAlternateScreen)?;
        term.show_cursor()?;
        Ok(())
    }

    /// Headless diagnostic: connect and poll exactly like `run()` (drain/pump/self-heal)
    /// for `secs` seconds, printing pump state + latest telemetry to stderr. No TUI.
    pub fn poll_diag(mut self, secs: u64) -> Result<()> {
        self.tx.connect()?;
        self.state.connected = self.tx.is_connected();
        self.flush_bus(300);
        for q in ["ping", "get xl.odr", "get g.odr"] {
            self.init_queue.push_back(q.to_string());
        }
        self.angle_engine.calibrate_gyro(40);
        let end = Instant::now() + Duration::from_secs(secs);
        let mut last = Instant::now() - Duration::from_millis(500);
        let mut tel_updates = 0u32;
        let mut prev_ms = None;
        let mut last_sent = String::new();
        while Instant::now() < end {
            let before = self.state.last_tel.as_ref().map(|t| t.ms);
            self.drain_transport();
            let after = self.state.last_tel.as_ref().map(|t| t.ms);
            if after != before && after.is_some() {
                tel_updates += 1;
                prev_ms = after;
            }
            // record what pump is about to send
            let snapshot = self
                .pending
                .front()
                .cloned()
                .or_else(|| self.init_queue.front().cloned())
                .unwrap_or_else(|| if self.polling { "read".into() } else { "—".into() });
            if !self.awaiting {
                last_sent = snapshot;
            }
            self.pump();
            self.config_self_heal();
            self.telemetry_watchdog();
            if last.elapsed() >= Duration::from_millis(500) {
                let ang = self.state.last_angles.map(|a| {
                    format!(
                        "12[{:+.1},{:+.1}] 16[{:+.1},{:+.1}] comp[{:+.1},{:+.1}]",
                        a.a12.0, a.a12.1, a.a16.0, a.a16.1, a.comp.0, a.comp.1
                    )
                });
                eprintln!(
                    "tel_updates={tel_updates} last_ms={prev_ms:?} awaiting={} init={} cfg={} last_sent={last_sent:?} углы={ang:?}",
                    self.awaiting,
                    self.init_queue.len(),
                    self.state.config.len(),
                );
                last = Instant::now();
            }
            std::thread::sleep(Duration::from_millis(10));
        }
        eprintln!("config = {:?}", self.state.config);
        Ok(())
    }
}

// ── tests ─────────────────────────────────────────────────────────────────────

#[cfg(test)]
mod tests {
    use super::*;
    use crate::transport::MockTransport;

    fn app_with(input: &str) -> App {
        let mut a = App::new(Box::new(MockTransport::new(vec![])));
        a.input.buffer = input.to_string();
        a
    }

    fn pending(a: &App) -> Vec<String> {
        a.pending.iter().cloned().collect()
    }

    #[test]
    fn submit_rate_queues_set_xl_odr() {
        let mut a = app_with("/rate 104");
        a.submit().unwrap();
        assert_eq!(pending(&a), vec!["set xl.odr 104".to_string()]);
        assert!(a.input.buffer.is_empty());
    }

    #[test]
    fn submit_preset_queues_all_primitives() {
        let mut a = app_with("/preset lowpower");
        a.submit().unwrap();
        assert_eq!(
            pending(&a),
            vec![
                "set xl.odr 12.5".to_string(),
                "set xl.mode 1".to_string(),
                "set g.odr off".to_string(),
            ]
        );
    }

    #[test]
    fn stream_verbs_become_poll_control_not_wire() {
        let mut a = app_with("/accel");
        a.submit().unwrap();
        assert!(a.polling, "/accel should enable polling");
        assert!(pending(&a).is_empty(), "/accel must not send a wire command");
        a.input.buffer = "/stop".to_string();
        a.submit().unwrap();
        assert!(!a.polling, "/stop should pause polling");
    }

    #[test]
    fn submit_quit_stops_running() {
        let mut a = app_with("/quit");
        a.submit().unwrap();
        assert!(!a.running);
    }

    #[test]
    fn submit_unknown_pushes_history_hint() {
        let mut a = app_with("/zzz");
        a.submit().unwrap();
        assert!(a.state.history.last().unwrap().contains("zzz"));
        assert!(pending(&a).is_empty());
    }

    #[test]
    fn empty_enter_autocompletes_no_device_command() {
        let mut a = app_with("");
        a.submit().unwrap();
        assert!(a.running);
        assert!(pending(&a).is_empty()); // nothing reaches the wire
        assert!(!a.input.buffer.is_empty()); // highlighted command dropped into the input
    }

    #[test]
    fn select_then_type_args_then_run() {
        // first Enter on a partial filter autocompletes the command name into the input...
        let mut a = app_with("ra");
        a.submit().unwrap();
        assert!(a.input.buffer.ends_with(' '), "expected '<name> ', got {:?}", a.input.buffer);
        assert!(pending(&a).is_empty(), "must not run yet");
        // ...then typing an argument and pressing Enter runs it
        a.input.buffer.push('4');
        a.submit().unwrap();
        assert_eq!(pending(&a).len(), 1, "second Enter should dispatch one wire command");
    }

    #[test]
    fn lone_unmatched_token_hints_not_wire() {
        // "accel" is a hidden data command -> no match -> must NOT be sent to the wire
        let mut a = app_with("accel");
        a.submit().unwrap();
        assert!(pending(&a).is_empty(), "lone non-command must not reach the wire");
        assert!(a.state.history.last().unwrap().contains("accel"));
    }

    #[test]
    fn noarg_command_with_extra_args_warns_and_runs() {
        let mut a = app_with("info now");
        a.submit().unwrap();
        assert_eq!(pending(&a), vec!["info".to_string()]);
        assert!(a.state.history.iter().any(|h| h.contains("не принимает")));
    }

    #[test]
    fn raw_multitoken_passthrough_still_works() {
        let mut a = app_with("set xl.fs 4");
        a.submit().unwrap();
        assert_eq!(pending(&a), vec!["set xl.fs 4".to_string()]);
    }

    #[test]
    fn esc_clears_input_does_not_quit() {
        let mut a = app_with("/ra");
        a.on_key(KeyEvent::new(KeyCode::Esc, KeyModifiers::NONE)).unwrap();
        assert!(a.input.buffer.is_empty());
        assert!(a.running);
    }

    #[test]
    fn ctrl_c_quits() {
        let mut a = app_with("");
        a.on_key(KeyEvent::new(KeyCode::Char('c'), KeyModifiers::CONTROL)).unwrap();
        assert!(!a.running);
    }

    #[test]
    fn drain_applies_incoming_to_state() {
        let mut a = App::new(Box::new(MockTransport::new(vec![
            "val xl.odr=104 unit=Hz".to_string(),
            "tel ms=9 xl_mg=1,2,3".to_string(),
        ])));
        a.drain_transport();
        assert_eq!(a.state.config.get("xl.odr").map(String::as_str), Some("104"));
        assert_eq!(a.state.last_tel.as_ref().unwrap().ms, 9);
    }
}

