// views.rs — live dashboard panels (accel/gyro/temp/angles), angles math, reg formatter, CsvRecorder
use crate::proto::Telemetry;
use crate::ui::theme::Theme;
use ratatui::style::{Color, Style};
use ratatui::text::{Line, Span};
use std::fs::File;
use std::io::{self, Write};

// ── helpers ───────────────────────────────────────────────────────────────────

fn style_fg(c: Color) -> Style {
    Style::default().fg(c)
}

fn val_span(s: String, theme: &Theme) -> Span<'static> {
    Span::styled(s, theme.value_style())
}

// ── angles ────────────────────────────────────────────────────────────────────

/// Compute roll/pitch in degrees from accelerometer vector (mg).
/// Flat (z = +1g, x = y = 0) -> (0.0, 0.0).
pub fn angles(t: &Telemetry) -> Option<(f32, f32)> {
    let [x, y, z] = t.xl_mg?;
    let (x, y, z) = (x as f32, y as f32, z as f32);
    let roll = y.atan2(z).to_degrees();
    let pitch = (-x).atan2((y * y + z * z).sqrt()).to_degrees();
    Some((roll, pitch))
}

// ── live panels (multi-line bodies for the dashboard) ──────────────────────────

const DASH: &str = "\u{2014}"; // em dash for "no data"

/// Three X/Y/Z rows from an int triple, value rendered with `color` via `fmt`.
fn axis_rows(
    data: Option<[i32; 3]>,
    color: Color,
    theme: &Theme,
    fmt: impl Fn(i32) -> String,
) -> Vec<Line<'static>> {
    match data {
        Some([x, y, z]) => [("X", x), ("Y", y), ("Z", z)]
            .into_iter()
            .map(|(lbl, v)| {
                Line::from(vec![
                    Span::styled(format!(" {lbl}  "), theme.dim_style()),
                    Span::styled(fmt(v), style_fg(color)),
                ])
            })
            .collect(),
        None => vec![Line::from(Span::styled(format!("  {DASH}"), theme.dim_style()))],
    }
}

pub fn panel_accel(tel: Option<&Telemetry>, theme: &Theme) -> Vec<Line<'static>> {
    axis_rows(tel.and_then(|t| t.xl_mg), theme.accel, theme, |v| format!("{v:>7}"))
}

pub fn panel_gyro(tel: Option<&Telemetry>, theme: &Theme) -> Vec<Line<'static>> {
    axis_rows(tel.and_then(|t| t.g_mdps), theme.gyro, theme, |v| {
        format!("{:>8.2}", v as f32 / 1000.0)
    })
}

pub fn panel_temp(tel: Option<&Telemetry>, theme: &Theme) -> Vec<Line<'static>> {
    match tel.and_then(|t| t.temp_c) {
        Some(c) => vec![
            Line::from(""),
            Line::from(Span::styled(format!("  {c:.2} \u{b0}C"), style_fg(theme.temp))),
        ],
        None => vec![Line::from(Span::styled(format!("  {DASH}"), theme.dim_style()))],
    }
}

pub fn panel_angles(tel: Option<&Telemetry>, theme: &Theme) -> Vec<Line<'static>> {
    match tel.and_then(angles) {
        Some((roll, pitch)) => {
            let st = |a: f32| {
                if a.abs() > 45.0 {
                    theme.err_style()
                } else {
                    theme.value_style()
                }
            };
            vec![
                Line::from(vec![
                    Span::styled(" roll  ".to_string(), theme.dim_style()),
                    Span::styled(format!("{roll:+6.1}\u{b0}"), st(roll)),
                ]),
                Line::from(vec![
                    Span::styled(" pitch ".to_string(), theme.dim_style()),
                    Span::styled(format!("{pitch:+6.1}\u{b0}"), st(pitch)),
                ]),
            ]
        }
        None => vec![Line::from(Span::styled(format!("  {DASH}"), theme.dim_style()))],
    }
}

// ── incv3 Modbus panel ──────────────────────────────────────────────────────────

/// Multi-line body for the incv3 Modbus dashboard (mode/angles/raw G/temp/version/UUID/status).
pub fn panel_incv3(st: &crate::modbus_app::ModbusState, theme: &Theme) -> Vec<Line<'static>> {
    use crate::modbus_app::{boot_status_flags, uuid_hex, DeviceMode};
    let mut body: Vec<Line> = Vec::new();

    // header: connection + detected mode + version
    let conn = if st.connected { "\u{25cf} connected" } else { "\u{25cb} disconnected" };
    let mode_style = match st.mode {
        DeviceMode::App => theme.ok_style(),
        DeviceMode::Boot => theme.warn_style(),
        DeviceMode::Unknown => theme.dim_style(),
    };
    body.push(Line::from(vec![
        Span::styled(format!(" {conn}   "), theme.dim_style()),
        Span::styled("режим ", theme.dim_style()),
        Span::styled(st.mode.label().to_string(), mode_style),
        Span::styled(format!("   id={}   polls={}", st.dev_id, st.polls), theme.dim_style()),
    ]));
    let ver = st
        .version
        .map(|v| format!("0x{v:04X}"))
        .unwrap_or_else(|| DASH.to_string());
    let hw = st.hwver.map(|v| format!("0x{v:04X}")).unwrap_or_else(|| DASH.to_string());
    body.push(Line::from(vec![
        Span::styled(" version ".to_string(), theme.dim_style()),
        Span::styled(ver, theme.value_style()),
        Span::styled("   hwver ".to_string(), theme.dim_style()),
        Span::styled(hw, theme.value_style()),
    ]));

    body.push(Line::from(""));

    // angles (prefer 0.01° precision; fall back to whole-degree registers)
    let angle_line = |label: &str, vals: Option<[f32; 3]>| -> Line<'static> {
        match vals {
            Some([x, y, z]) => Line::from(vec![
                Span::styled(format!(" {label} "), theme.dim_style()),
                Span::styled(format!("X{x:+7.2}\u{b0}  "), style_fg(theme.accel)),
                Span::styled(format!("Y{y:+7.2}\u{b0}  "), style_fg(theme.accel)),
                Span::styled(format!("Z{z:+7.2}\u{b0}"), style_fg(theme.accel)),
            ]),
            None => Line::from(Span::styled(format!(" {label} {DASH}"), theme.dim_style())),
        }
    };
    body.push(angle_line("угол ", st.angles_deg_f()));
    if let Some([x, y, z]) = st.angle_deg {
        body.push(Line::from(vec![
            Span::styled(" целые ".to_string(), theme.dim_style()),
            Span::styled(format!("X{x:+5}\u{b0}    Y{y:+5}\u{b0}    Z{z:+5}\u{b0}"), theme.dim_style()),
        ]));
    }

    // temperature
    let temp = st
        .temp
        .map(|t| format!("{t}"))
        .unwrap_or_else(|| DASH.to_string());
    body.push(Line::from(vec![
        Span::styled(" temp ".to_string(), theme.dim_style()),
        Span::styled(temp, style_fg(theme.temp)),
        Span::styled("  (reg 0x08)".to_string(), theme.dim_style()),
    ]));

    // raw G + T
    match st.raw_g {
        Some([gx, gy, gz, t]) => body.push(Line::from(vec![
            Span::styled(" raw  ".to_string(), theme.dim_style()),
            Span::styled(
                format!("Gx{gx:+7}  Gy{gy:+7}  Gz{gz:+7}  T{t:+6}"),
                style_fg(theme.gyro),
            ),
        ])),
        None => body.push(Line::from(Span::styled(format!(" raw  {DASH}"), theme.dim_style()))),
    }

    // boot status (only meaningful in BOOT)
    if st.mode == DeviceMode::Boot {
        let s = st
            .boot_status
            .map(boot_status_flags)
            .unwrap_or_else(|| DASH.to_string());
        body.push(Line::from(vec![
            Span::styled(" status ".to_string(), theme.dim_style()),
            Span::styled(s, theme.value_style()),
        ]));
    }

    // UUID
    body.push(Line::from(vec![
        Span::styled(" uuid ".to_string(), theme.dim_style()),
        Span::styled(uuid_hex(&st.uuid), theme.dim_style()),
    ]));

    if let Some(note) = &st.last_note {
        body.push(Line::from(Span::styled(format!(" ! {note}"), theme.err_style())));
    }

    body
}

pub fn fmt_reg(addr: u8, value: u8, name: &str, changed: bool, theme: &Theme) -> Line<'static> {
    let mut spans = vec![
        Span::styled(format!("0x{addr:02X}="), theme.dim_style()),
        val_span(format!("0x{value:02X}"), theme),
        Span::styled(format!(" {name}"), theme.dim_style()),
    ];
    if changed {
        spans.push(Span::styled(" chg".to_string(), theme.warn_style()));
    }
    Line::from(spans)
}

// ── CsvRecorder ───────────────────────────────────────────────────────────────

pub struct CsvRecorder {
    file: File,
}

impl CsvRecorder {
    pub fn create(path: &str) -> io::Result<Self> {
        let mut file = File::create(path)?;
        writeln!(file, "ms,xl_x,xl_y,xl_z,g_x,g_y,g_z,temp_c,st")?;
        Ok(Self { file })
    }

    pub fn write_tel(&mut self, t: &Telemetry) -> io::Result<()> {
        let triple = |v: Option<[i32; 3]>| match v {
            Some([a, b, c]) => format!("{a},{b},{c}"),
            None => ",,".to_string(),
        };
        let temp = t.temp_c.map(|c| format!("{c}")).unwrap_or_default();
        let st = t.st.map(|s| s.to_string()).unwrap_or_default();
        writeln!(
            self.file,
            "{},{},{},{},{}",
            t.ms,
            triple(t.xl_mg),
            triple(t.g_mdps),
            temp,
            st
        )?;
        self.file.flush()
    }
}

// ── tests ─────────────────────────────────────────────────────────────────────

#[cfg(test)]
mod tests {
    use super::*;
    use crate::proto::Telemetry;
    use crate::ui::theme::Theme;

    fn tel_xl(x: i32, y: i32, z: i32) -> Telemetry {
        Telemetry { ms: 1, xl_mg: Some([x, y, z]), ..Default::default() }
    }

    #[test]
    fn angles_flat_is_zero() {
        let (roll, pitch) = angles(&tel_xl(0, 0, 1000)).unwrap();
        assert!(roll.abs() < 0.01, "roll {roll}");
        assert!(pitch.abs() < 0.01, "pitch {pitch}");
    }

    #[test]
    fn angles_tilt_x_gives_pitch() {
        let (_roll, pitch) = angles(&tel_xl(1000, 0, 0)).unwrap();
        assert!((pitch + 90.0).abs() < 0.5, "pitch {pitch}");
    }

    #[test]
    fn angles_none_without_accel() {
        assert!(angles(&Telemetry { ms: 1, ..Default::default() }).is_none());
    }

    #[test]
    fn panel_accel_contains_values() {
        let t = Theme::default_theme();
        let rows = panel_accel(Some(&tel_xl(178, 965, 122)), &t);
        let text: String = rows
            .iter()
            .flat_map(|l| l.spans.iter())
            .map(|s| s.content.to_string())
            .collect();
        assert!(text.contains("178"));
        assert!(text.contains("965"));
        assert!(text.contains("122"));
    }

    #[test]
    fn fmt_reg_changed_uses_warn_color() {
        let t = Theme::default_theme();
        let line = fmt_reg(0x10, 0x40, "CTRL1_XL", true, &t);
        assert!(line.spans.iter().any(|s| s.style == t.warn_style()));
    }

    #[test]
    fn csv_recorder_writes_header_and_row() {
        let dir = std::env::temp_dir();
        let path = dir.join("incctl_test.csv");
        let p = path.to_str().unwrap();
        {
            let mut r = CsvRecorder::create(p).unwrap();
            r.write_tel(&Telemetry {
                ms: 5,
                xl_mg: Some([1, 2, 3]),
                g_mdps: Some([4, 5, 6]),
                temp_c: Some(20.5),
                st: Some(7),
                raw: false,
            })
            .unwrap();
        }
        let body = std::fs::read_to_string(p).unwrap();
        assert!(body.starts_with("ms,xl_x,xl_y,xl_z,g_x,g_y,g_z,temp_c,st"));
        assert!(body.contains("5,1,2,3,4,5,6,20.5,7"));
        std::fs::remove_file(p).ok();
    }
}
