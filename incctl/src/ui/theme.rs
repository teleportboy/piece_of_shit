// incctl/src/ui/theme.rs
use ratatui::style::{Color, Modifier, Style};

#[derive(Debug, Clone, Copy)]
pub struct Theme {
    pub command: Color,
    pub dim: Color,
    pub border: Color,
    pub ok: Color,
    pub err: Color,
    pub warn: Color,
    pub evt: Color,
    pub accel: Color,
    pub gyro: Color,
    pub temp: Color,
    pub value: Color,
    pub sel_bg: Color,    // selection bar background (full-row highlight)
    pub match_fg: Color,  // typed-substring highlight inside a command name
    pub match_mod: Modifier,
    pub mono: bool,
}

impl Theme {
    /// Colors per spec §6.
    pub fn default_theme() -> Self {
        Theme {
            command: Color::Cyan,            // /name in the browser
            dim: Color::DarkGray,            // descriptions, ghost-text, labels
            border: Color::Blue,             // frames, zone titles
            ok: Color::Green,                // ok / success / connected ●
            err: Color::Red,                 // err / fail / disconnected ●
            warn: Color::Yellow,             // changed reg / warning / connecting ●
            evt: Color::Magenta,             // evt events
            accel: Color::Cyan,              // accel values
            gyro: Color::Blue,               // gyro values
            temp: Color::Yellow,             // temp values
            value: Color::White,             // generic numeric values (bright white)
            sel_bg: Color::Rgb(48, 54, 78),  // soft indigo-gray selection bar
            match_fg: Color::Yellow,         // matched substring (no inversion)
            match_mod: Modifier::BOLD,
            mono: false,
        }
    }

    /// Monochrome graceful-degrade: no colors; selection uses REVERSED so it stays visible.
    pub fn mono() -> Self {
        let c = Color::Reset;
        Theme {
            command: c, dim: c, border: c, ok: c, err: c, warn: c,
            evt: c, accel: c, gyro: c, temp: c, value: c,
            sel_bg: c, match_fg: c,
            match_mod: Modifier::BOLD | Modifier::UNDERLINED,
            mono: true,
        }
    }

    pub fn command_style(&self) -> Style { Style::default().fg(self.command) }
    pub fn dim_style(&self) -> Style { Style::default().fg(self.dim) }
    pub fn ok_style(&self) -> Style { Style::default().fg(self.ok) }
    pub fn err_style(&self) -> Style { Style::default().fg(self.err) }
    pub fn warn_style(&self) -> Style { Style::default().fg(self.warn) }
    pub fn evt_style(&self) -> Style { Style::default().fg(self.evt) }
    pub fn value_style(&self) -> Style { Style::default().fg(self.value) }
    pub fn border_style(&self) -> Style { Style::default().fg(self.border) }

    /// Typed-substring highlight inside a command name (color + bold, never inverted).
    pub fn match_style(&self) -> Style {
        Style::default().fg(self.match_fg).add_modifier(self.match_mod)
    }

    /// Semantic-group label in the command grid (bold accent).
    pub fn group_style(&self) -> Style {
        if self.mono {
            Style::default().add_modifier(Modifier::BOLD)
        } else {
            Style::default().fg(self.warn).add_modifier(Modifier::BOLD)
        }
    }

    /// Full-row selection bar: a soft background tint in color mode, REVERSED in mono.
    pub fn sel_style(&self) -> Style {
        if self.mono {
            Style::default().add_modifier(Modifier::REVERSED)
        } else {
            Style::default().bg(self.sel_bg)
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn theme_builds_with_spec_colors() {
        let t = Theme::default_theme();
        assert_eq!(t.command, Color::Cyan);
        assert_eq!(t.border, Color::Blue);
        assert_eq!(t.ok, Color::Green);
        assert_eq!(t.err, Color::Red);
        assert_eq!(t.warn, Color::Yellow);
        assert_eq!(t.evt, Color::Magenta);
        assert_eq!(t.accel, Color::Cyan);
        assert_eq!(t.gyro, Color::Blue);
        assert_eq!(t.temp, Color::Yellow);
        assert_eq!(t.value, Color::White);
        // selection highlight is a background tint, NOT a reversed/inverted block
        assert!(!t.match_mod.contains(Modifier::REVERSED));
        let sel = t.sel_style();
        assert_eq!(sel.bg, Some(t.sel_bg));
        // style accessors don't panic
        let _ = t.command_style();
        let _ = t.match_style();
    }

    #[test]
    fn mono_is_all_reset_and_reversed_selection() {
        let t = Theme::mono();
        assert_eq!(t.command, Color::Reset);
        assert_eq!(t.value, Color::Reset);
        assert!(t.mono);
        assert!(t.sel_style().add_modifier.contains(Modifier::REVERSED));
    }
}
