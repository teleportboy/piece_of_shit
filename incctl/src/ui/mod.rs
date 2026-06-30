// ui/mod.rs — command-browser dashboard (NOT a chat):
//   live panels · settings · [ command grid | wide info panel ] · responses · input · status
// Commands are ALWAYS visible (no `/` needed). Typing filters + auto-selects the best
// match; ↑↓←→ move the selection; the info panel explains the highlighted command.

pub mod theme;

use crate::catalog::{self, Command};
use crate::state::AppState;
use crate::ui::theme::Theme;
use crate::views;
use ratatui::layout::Rect;
use ratatui::text::{Line, Span};
use ratatui::widgets::{Block, Borders, Paragraph};
use ratatui::Frame;

// --------------------------------------------------------------------------
// InputState — free text + grouped-grid selection (slashless command browser)
// --------------------------------------------------------------------------

pub struct InputState {
    pub buffer: String,
    pub cursor: usize, // byte index into buffer
    pub sel: usize,    // selected command (flat index into grouped list)
}

impl InputState {
    pub fn new() -> Self {
        Self {
            buffer: String::new(),
            cursor: 0,
            sel: 0,
        }
    }

    /// First whitespace-delimited token — the part that filters the command list.
    pub fn head(&self) -> &str {
        self.buffer.split_whitespace().next().unwrap_or("")
    }

    /// Everything after the first token — the typed arguments (trimmed).
    pub fn args_str(&self) -> String {
        let mut it = self.buffer.splitn(2, char::is_whitespace);
        it.next();
        it.next().unwrap_or("").trim().to_string()
    }

    /// Matching commands in grouped display order (the order the grid renders and
    /// `sel` indexes into).
    pub fn filtered(&self) -> Vec<&'static Command> {
        catalog::flat(self.head())
    }

    /// Matching commands organised into ordered semantic groups (for the grid).
    pub fn groups(&self) -> Vec<(&'static str, Vec<&'static Command>)> {
        catalog::grouped(self.head())
    }

    /// Flat index of the best match for the current text (what typing auto-selects).
    pub fn best_index(&self) -> usize {
        catalog::best_index(self.head())
    }

    pub fn selected_command(&self) -> Option<&'static Command> {
        let f = self.filtered();
        if f.is_empty() {
            return None;
        }
        Some(f[self.sel.min(f.len() - 1)])
    }
}

impl Default for InputState {
    fn default() -> Self {
        Self::new()
    }
}

// --------------------------------------------------------------------------
// Pure helpers (unit-tested)
// --------------------------------------------------------------------------

/// Split a command name into spans, highlighting the first occurrence of `needle`.
/// When `needle` is empty, returns a single span with the full name.
pub fn match_spans(name: &'static str, needle: &str, theme: &Theme) -> Vec<Span<'static>> {
    if needle.is_empty() {
        return vec![Span::styled(name, theme.command_style())];
    }
    let lname = name.to_ascii_lowercase();
    let lneedle = needle.to_ascii_lowercase();
    match lname.find(&lneedle) {
        Some(pos) => {
            let end = pos + lneedle.len();
            let mut spans: Vec<Span<'static>> = Vec::new();
            if pos > 0 {
                spans.push(Span::styled(name[..pos].to_string(), theme.command_style()));
            }
            spans.push(Span::styled(name[pos..end].to_string(), theme.match_style()));
            if end < name.len() {
                spans.push(Span::styled(name[end..].to_string(), theme.command_style()));
            }
            spans
        }
        None => vec![Span::styled(name, theme.command_style())],
    }
}

/// Friendly rendering of a config value for the info panel.
fn pretty_cfg(key: &str, v: &str) -> String {
    match key {
        "xl.odr" | "g.odr" => {
            if v == "off" || v == "0" {
                "выкл".to_string()
            } else {
                format!("{v} Hz")
            }
        }
        "xl.fs" => format!("\u{b1}{v} g"),
        "g.fs" => format!("\u{b1}{v} dps"),
        "xl.mode" | "g.mode" => match v {
            "0" => "high-perf".to_string(),
            "1" => "low-power".to_string(),
            other => other.to_string(),
        },
        "xl.lpf2" => match v {
            "1" => "вкл".to_string(),
            "0" => "выкл".to_string(),
            other => other.to_string(),
        },
        _ => v.to_string(),
    }
}

/// One command cell, padded to `cell_w`, with the selection bar applied when selected.
fn grid_cell(
    name: &'static str,
    needle: &str,
    selected: bool,
    cell_w: usize,
    theme: &Theme,
) -> Vec<Span<'static>> {
    let mut spans: Vec<Span<'static>> = vec![Span::raw(" ")]; // leading pad
    spans.extend(match_spans(name, needle, theme));
    let used = 1 + name.len();
    let pad = cell_w.saturating_sub(used);
    spans.push(Span::raw(" ".repeat(pad)));
    if selected {
        let sel = theme.sel_style();
        for s in spans.iter_mut() {
            s.style = s.style.patch(sel);
        }
    }
    spans
}

// --------------------------------------------------------------------------
// render — panels / output / info / input / grouped command grid
// --------------------------------------------------------------------------

const LABEL_W: usize = 14; // left gutter for the group label in the grid

fn cell_w_for(list: &[&Command]) -> usize {
    let m = list
        .iter()
        .map(|c| c.name.trim_start_matches('/').len())
        .max()
        .unwrap_or(8);
    (m + 2).max(9)
}

/// Number of text rows the grouped grid needs at a given interior width.
fn grouped_rows(input: &InputState, inner_w: usize) -> usize {
    let groups = input.groups();
    if groups.is_empty() {
        return 1;
    }
    let cell_w = cell_w_for(&input.filtered());
    let per_row = (inner_w.saturating_sub(LABEL_W) / cell_w).max(1);
    groups.iter().map(|(_, c)| c.len().div_ceil(per_row)).sum()
}

pub fn render(frame: &mut Frame, state: &AppState, input: &InputState, theme: &Theme) {
    let area = frame.area();
    let g_rows = grouped_rows(input, area.width.saturating_sub(2) as usize);
    let want_grid = (g_rows as u16 + 2).clamp(3, 16);

    // Top-down manual allocation. Screen order: panels / output(flex) / info / input / grid.
    // The input row is always reserved so a short terminal can never hide it.
    let h = area.height;
    let panels_h = 6u16.min(h);
    let rem0 = h - panels_h;
    let input_h: u16 = if rem0 >= 1 { 1 } else { 0 };
    let rem1 = rem0 - input_h;
    let grid_h = want_grid.min(rem1.saturating_sub(2)); // keep >=2 for output+info
    let rem2 = rem1 - grid_h;
    let info_h = 7u16.min(rem2.saturating_sub(1)); // keep >=1 for output
    let output_h = rem2 - info_h;

    let mut y = area.y;
    let mut carve = |height: u16| {
        let r = Rect::new(area.x, y, area.width, height);
        y += height;
        r
    };
    let r_panels = carve(panels_h);
    let r_out = carve(output_h);
    let r_info = carve(info_h);
    let r_in = carve(input_h);
    let r_grid = carve(grid_h);

    render_panels(frame, r_panels, state, theme);
    render_output(frame, r_out, state, theme);
    render_info(frame, r_info, state, input, theme);
    render_input(frame, r_in, input, theme);
    render_grid(frame, r_grid, input, theme);
}

fn render_panels(frame: &mut Frame, area: Rect, state: &AppState, theme: &Theme) {
    if area.height == 0 || area.width < 4 {
        return;
    }
    let tel = state.last_tel.as_ref();
    let panels: [(&str, Vec<Line>); 4] = [
        ("accel (LSB)", views::panel_accel(tel, theme)),
        ("gyro \u{b0}/s", views::panel_gyro(tel, theme)),
        ("temp", views::panel_temp(tel, theme)),
        ("углы\u{b0}  roll pitch", views::panel_angles3(state.last_angles, theme)),
    ];
    let pw = area.width / 4;
    for (i, (title, body)) in panels.into_iter().enumerate() {
        let x = area.x + (i as u16) * pw;
        let w = if i == 3 { area.width - 3 * pw } else { pw };
        let r = Rect::new(x, area.y, w, area.height);
        let widget = Paragraph::new(body).block(
            Block::default()
                .borders(Borders::ALL)
                .title(title)
                .border_style(theme.border_style()),
        );
        frame.render_widget(widget, r);
    }
}

fn render_grid(frame: &mut Frame, area: Rect, input: &InputState, theme: &Theme) {
    let block = Block::default()
        .borders(Borders::ALL)
        .title("команды  ·  \u{2191}\u{2193}\u{2190}\u{2192} выбор · Enter выбрать/запустить · Esc очистить · Ctrl+C выход")
        .border_style(theme.border_style());
    let inner = block.inner(area);
    frame.render_widget(block, area);
    if inner.height == 0 || inner.width == 0 {
        return;
    }

    let groups = input.groups();
    let needle = input.head();
    if groups.is_empty() {
        frame.render_widget(
            Paragraph::new(Line::from(Span::styled(" нет совпадений", theme.dim_style()))),
            inner,
        );
        return;
    }

    let flat = input.filtered();
    let needle = needle.trim_start_matches('/'); // highlight matches the slashless name
    let sel = input.sel.min(flat.len().saturating_sub(1));
    let cell_w = cell_w_for(&flat);
    let inner_w = inner.width as usize;
    let per_row = (inner_w.saturating_sub(LABEL_W) / cell_w).max(1);

    // build one or more rows per group (label gutter + wrapped command cells)
    let mut lines: Vec<Line> = Vec::new();
    let mut flat_idx = 0usize;
    let mut sel_line = 0usize;
    for (label, cmds) in &groups {
        for (ri, chunk) in cmds.chunks(per_row).enumerate() {
            let mut spans: Vec<Span> = Vec::new();
            let lab = if ri == 0 {
                format!(" {label:<w$}", w = LABEL_W - 1)
            } else {
                " ".repeat(LABEL_W)
            };
            spans.push(Span::styled(lab, theme.group_style()));
            for c in chunk {
                let dn = c.name.trim_start_matches('/');
                if flat_idx == sel {
                    sel_line = lines.len();
                }
                spans.extend(grid_cell(dn, needle, flat_idx == sel, cell_w, theme));
                flat_idx += 1;
            }
            lines.push(Line::from(spans));
        }
    }

    // vertical scroll so the selected command's row stays visible
    let visible = inner.height as usize;
    let offset = if lines.len() > visible && sel_line >= visible {
        (sel_line + 1 - visible).min(lines.len() - visible)
    } else {
        0
    };
    let shown: Vec<Line> = lines.into_iter().skip(offset).take(visible).collect();
    frame.render_widget(Paragraph::new(shown), inner);
}

fn render_info(frame: &mut Frame, area: Rect, state: &AppState, input: &InputState, theme: &Theme) {
    let sel = input.selected_command();
    let title = sel
        .map(|c| c.name.trim_start_matches('/').to_string())
        .unwrap_or_else(|| "\u{2014}".to_string());
    let block = Block::default()
        .borders(Borders::ALL)
        .title(format!("инфо · {title}"))
        .border_style(theme.border_style());
    let inner = block.inner(area);
    frame.render_widget(block, area);
    if inner.height == 0 {
        return;
    }

    let Some(c) = sel else {
        frame.render_widget(
            Paragraph::new(Line::from(Span::styled(" наведись на команду", theme.dim_style()))),
            inner,
        );
        return;
    };

    let name = c.name.trim_start_matches('/');
    let mut body: Vec<Line> = Vec::new();
    // header: name + args (what it takes) and the one-line desc (what it does)
    let mut hdr = vec![Span::styled(name.to_string(), theme.command_style())];
    if !c.args.is_empty() {
        hdr.push(Span::styled(format!("  {}", c.args), theme.dim_style()));
    }
    if !c.cfg_key.is_empty() {
        if let Some(v) = state.config.get(c.cfg_key) {
            hdr.push(Span::styled("    сейчас: ", theme.dim_style()));
            hdr.push(Span::styled(pretty_cfg(c.cfg_key, v), theme.value_style()));
        }
    }
    body.push(Line::from(hdr));
    body.push(Line::from(Span::styled(c.desc.to_string(), theme.value_style())));
    for h in c.help {
        body.push(Line::from(Span::styled(h.to_string(), theme.dim_style())));
    }
    frame.render_widget(Paragraph::new(body), inner);
}

fn render_output(frame: &mut Frame, area: Rect, state: &AppState, theme: &Theme) {
    let title = format!(
        "IncV3 · ISM330DLC · {} {}",
        if state.connected { "\u{25cf}" } else { "\u{25cb}" },
        if state.connected { "connected" } else { "disconnected" }
    );
    let block = Block::default()
        .borders(Borders::ALL)
        .title(title)
        .border_style(theme.border_style());
    let inner = block.inner(area);
    frame.render_widget(block, area);
    if inner.height == 0 {
        return;
    }
    // command-execution log, bottom-anchored (newest at the bottom)
    let visible = inner.height as usize;
    let mut body: Vec<Line> = state.output.iter().rev().take(visible).cloned().collect();
    body.reverse();
    while body.len() < visible {
        body.insert(0, Line::from(""));
    }
    frame.render_widget(Paragraph::new(body), inner);
}

fn render_input(frame: &mut Frame, area: Rect, input: &InputState, theme: &Theme) {
    let mut spans: Vec<Span> = vec![Span::raw("\u{203a} "), Span::raw(input.buffer.clone())];
    // ghost-text: when a command is selected and no args typed yet, hint its args
    if input.args_str().is_empty() {
        if let Some(c) = input.selected_command() {
            if !c.args.is_empty() && !input.buffer.is_empty() {
                spans.push(Span::styled(format!("  {}", c.args), theme.dim_style()));
            }
        }
    }
    frame.render_widget(Paragraph::new(Line::from(spans)), area);
    // place the caret by CHARACTER count (cursor is a byte index; Cyrillic is multi-byte),
    // saturate the cast, and never park the cursor when the row collapsed to height 0.
    if area.height > 0 && area.width > 0 {
        let end = input.cursor.min(input.buffer.len());
        let chars = input.buffer[..end].chars().count();
        let col = 2 + u16::try_from(chars).unwrap_or(u16::MAX);
        let cx = (area.x + col).min(area.x + area.width.saturating_sub(1));
        frame.set_cursor_position((cx, area.y));
    }
}

// --------------------------------------------------------------------------
// Tests
// --------------------------------------------------------------------------

#[cfg(test)]
mod tests {
    use super::*;
    use crate::ui::theme::Theme;

    #[test]
    fn head_and_args_split() {
        let mut i = InputState::new();
        i.buffer = "range 4".to_string();
        assert_eq!(i.head(), "range");
        assert_eq!(i.args_str(), "4");

        i.buffer = "save".to_string();
        assert_eq!(i.head(), "save");
        assert_eq!(i.args_str(), "");

        i.buffer = "rate  gyro 208".to_string();
        assert_eq!(i.head(), "rate");
        assert_eq!(i.args_str(), "gyro 208");
    }

    #[test]
    fn empty_buffer_lists_all_visible_commands() {
        let i = InputState::new();
        assert!(i.filtered().len() > 10);
        // best-first: a core command is selected by default
        assert_eq!(i.selected_command().map(|c| c.use_), Some("core"));
        // commands are organised into multiple semantic groups
        assert!(i.groups().len() >= 4);
    }

    #[test]
    fn typing_filters_and_selects_best() {
        let mut i = InputState::new();
        i.buffer = "range".to_string();
        // exact match ranks first
        assert_eq!(i.selected_command().map(|c| c.name), Some("/range"));
    }

    #[test]
    fn match_spans_splits_on_needle() {
        let t = Theme::default_theme();
        let spans = match_spans("range", "ang", &t);
        let texts: Vec<String> = spans.iter().map(|s| s.content.to_string()).collect();
        assert_eq!(texts, vec!["r".to_string(), "ang".to_string(), "e".to_string()]);
        assert_eq!(spans[1].style, t.match_style());
    }

    #[test]
    fn match_spans_no_needle_is_single_span() {
        let t = Theme::default_theme();
        let spans = match_spans("rate", "", &t);
        assert_eq!(spans.len(), 1);
        assert_eq!(spans[0].content.to_string(), "rate");
    }

    #[test]
    fn grid_cell_selected_gets_background() {
        let t = Theme::default_theme();
        let spans = grid_cell("range", "", true, 12, &t);
        // every span carries the selection background tint
        assert!(spans.iter().all(|s| s.style.bg == Some(t.sel_bg)));
    }

    #[test]
    fn pretty_cfg_formats_units() {
        assert_eq!(pretty_cfg("xl.fs", "2"), "\u{b1}2 g");
        assert_eq!(pretty_cfg("xl.odr", "104"), "104 Hz");
        assert_eq!(pretty_cfg("xl.mode", "1"), "low-power");
        assert_eq!(pretty_cfg("xl.lpf2", "1"), "вкл");
    }

    /// Deterministic full-screen render via TestBackend -> /tmp/incctl_render.txt.
    /// Verifies the real layout/cells without a device, pty, or terminal emulator.
    #[test]
    fn render_snapshot_to_file() {
        use crate::proto::Telemetry;
        use ratatui::backend::TestBackend;
        use ratatui::Terminal;

        let theme = Theme::default_theme();
        let mut state = AppState::new();
        state.connected = true;
        for kv in [
            "xl.odr=104", "xl.fs=2", "xl.mode=0", "xl.lpf2=1", "g.odr=104", "g.fs=250", "g.mode=0",
        ] {
            let (k, v) = kv.split_once('=').unwrap();
            state.config.insert(k.to_string(), v.to_string());
        }
        state.last_tel = Some(Telemetry {
            ms: 100,
            xl_mg: Some([20, -15, 1002]),
            g_mdps: Some([120, -30, 5]),
            temp_c: Some(24.5),
            st: Some(0),
            raw: false,
        });
        state.push_output(Line::from("ok xl.fs=2"));
        state.push_output(Line::from("g.odr=104 Hz"));

        let mut out = String::new();
        for (label, buf_text, sel) in [("EMPTY", "", 0usize), ("FILTER 'ra'", "ra", 1)] {
            let mut input = InputState::new();
            input.buffer = buf_text.to_string();
            input.sel = sel;
            let mut term = Terminal::new(TestBackend::new(132, 44)).unwrap();
            term.draw(|f| render(f, &state, &input, &theme)).unwrap();
            out.push_str(&format!("===================== {label} =====================\n"));
            let buf = term.backend().buffer();
            let area = buf.area;
            for y in 0..area.height {
                let mut line = String::new();
                for x in 0..area.width {
                    line.push_str(buf.cell((x, y)).map(|c| c.symbol()).unwrap_or(" "));
                }
                out.push_str(line.trim_end());
                out.push('\n');
            }
            out.push('\n');
        }
        std::fs::write("/tmp/incctl_render.txt", &out).unwrap();
        assert!(out.contains("команды"));
        assert!(out.contains("ISM330DLC")); // output window device-identity header
        assert!(out.contains("инфо"));
        assert!(out.contains("accel (LSB)")); // live panels present
        assert!(out.contains("углы")); // angle panel present (3 метода: акс12/акс16/+гиро)
        assert!(out.contains("настройки")); // semantic group label
    }

    /// On a short terminal the input prompt and the command grid (with its hint) must
    /// stay visible (regression guard for the Min()-starves-Length layout bug).
    #[test]
    fn short_terminal_keeps_input_and_grid_visible() {
        use ratatui::backend::TestBackend;
        use ratatui::Terminal;
        let theme = Theme::default_theme();
        let state = AppState::new();
        let input = InputState::new();
        for h in [10u16, 14, 18, 24] {
            let mut term = Terminal::new(TestBackend::new(100, h)).unwrap();
            term.draw(|f| render(f, &state, &input, &theme)).unwrap();
            let buf = term.backend().buffer();
            let whole: String = (0..h)
                .flat_map(|y| (0..buf.area.width).map(move |x| (x, y)))
                .map(|(x, y)| buf.cell((x, y)).map(|c| c.symbol().to_string()).unwrap_or_default())
                .collect();
            assert!(whole.contains('\u{203a}'), "input prompt hidden at h={h}");
            assert!(whole.contains("выбор"), "grid hint hidden at h={h}");
        }
    }

    /// Render at many edge terminal sizes (incl. tiny / very narrow / no-match filter)
    /// and assert nothing panics — guards the grid math (div/mod, indexing, scroll).
    #[test]
    fn render_edge_sizes_no_panic() {
        use ratatui::backend::TestBackend;
        use ratatui::Terminal;
        let theme = Theme::default_theme();
        let mut state = AppState::new();
        state.connected = true;
        state.config.insert("xl.odr".into(), "104".into());

        for &(w, h) in &[(132u16, 44u16), (80, 24), (60, 20), (40, 12), (24, 8), (10, 6), (200, 10)] {
            for buf in ["", "ra", "zzz-no-match", "range 4"] {
                let mut input = InputState::new();
                input.buffer = buf.to_string();
                input.sel = 99; // force out-of-range selection -> must clamp, not panic
                let mut term = Terminal::new(TestBackend::new(w, h)).unwrap();
                term.draw(|f| render(f, &state, &input, &theme))
                    .unwrap_or_else(|_| panic!("render panicked at {w}x{h} buf={buf:?}"));
            }
        }
    }
}
