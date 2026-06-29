// catalog.rs — Command table, resolve(), filter(), find()
// Command browser model: commands are always visible (no `/` needed to search),
// each carries a multi-line plain-Russian `help` rendered in the info panel, and
// `cfg_key` (when set) lets the info panel show the current device value.

use anyhow::{bail, Result};

pub type MapFn = fn(&[&str]) -> Result<Vec<String>>;

pub struct Command {
    pub name: &'static str,
    pub args: &'static str,
    pub desc: &'static str,
    pub hint: &'static str,
    pub group: &'static str,
    pub use_: &'static str, // core|useful|situational|niche
    /// Config key this command drives (for "сейчас: …" in the info panel). "" = none.
    pub cfg_key: &'static str,
    /// Multi-line plain-Russian explanation shown in the info panel.
    pub help: &'static [&'static str],
    pub map: MapFn,
}

#[derive(Debug)]
pub enum CompositeKind {
    Zero,
    Angles,
    RecordStart(String),
    RecordStop,
    Watch(u8),
    Help(Option<String>),
    Quit,
    Disconnect,
    Connect(Option<String>),
}

#[derive(Debug)]
pub enum Resolved {
    Cmds(Vec<String>),
    Composite(CompositeKind),
}

fn use_rank(u: &str) -> u8 {
    match u {
        "core" => 0,
        "useful" => 1,
        "situational" => 2,
        _ => 3, // niche
    }
}

/// Resolve "[accel|gyro] <value>" with a default target.
/// Returns (param_prefix, value) where prefix is "xl" or "g".
fn target_value<'a>(args: &'a [&'a str], default: &'static str) -> Result<(&'static str, &'a str)> {
    match args {
        [v] => Ok((default, v)),
        ["accel", v] => Ok(("xl", v)),
        ["gyro", v] => Ok(("g", v)),
        _ => bail!("expected [accel|gyro] <value>"),
    }
}

// --------------------------------------------------------------------------
// Per-command map functions
// --------------------------------------------------------------------------

fn map_rate(a: &[&str]) -> Result<Vec<String>> {
    let (t, v) = target_value(a, "xl")?;
    Ok(vec![format!("set {t}.odr {v}")])
}

fn map_range(a: &[&str]) -> Result<Vec<String>> {
    let v = a.first().ok_or_else(|| anyhow::anyhow!("/range <g>"))?;
    Ok(vec![format!("set xl.fs {v}")])
}

fn map_grange(a: &[&str]) -> Result<Vec<String>> {
    let v = a.first().ok_or_else(|| anyhow::anyhow!("/grange <dps>"))?;
    Ok(vec![format!("set g.fs {v}")])
}

fn map_filter(a: &[&str]) -> Result<Vec<String>> {
    // xl.lpf2 is a bool (accelerometer LPF2 enable) — map friendly words to 0/1.
    fn lpf2(m: &str) -> Result<&'static str> {
        match m {
            "off" | "0" => Ok("0"),
            "on" | "smooth" | "sharp" | "1" => Ok("1"),
            _ => bail!("/filter <off|on>"),
        }
    }
    match a {
        [m] | ["accel", m] => Ok(vec![format!("set xl.lpf2 {}", lpf2(m)?)]),
        ["gyro", n] => Ok(vec![format!("set g.lpf {n}")]), // gyro LPF1 bandwidth 0..3
        _ => bail!("/filter [accel <off|on> | gyro <0..3>]"),
    }
}

fn map_power(a: &[&str]) -> Result<Vec<String>> {
    let (t, v) = target_value(a, "xl")?;
    // xl.mode/g.mode are bools: hp = high-performance (0), lp = low-power (1).
    let n = match v {
        "hp" | "0" => "0",
        "lp" | "1" => "1",
        _ => bail!("/power [accel|gyro] <hp|lp>"),
    };
    Ok(vec![format!("set {t}.mode {n}")])
}

fn map_accel(_: &[&str]) -> Result<Vec<String>> {
    Ok(vec!["stream on".into(), "view accel".into()])
}

fn map_gyro(a: &[&str]) -> Result<Vec<String>> {
    match a {
        ["off"] => Ok(vec!["set g.odr off".into()]),
        ["on"] | [] => Ok(vec!["set g.odr 104".into()]),
        _ => bail!("/gyro <on|off>"),
    }
}

fn map_temp(_: &[&str]) -> Result<Vec<String>> {
    Ok(vec!["stream on".into(), "view temp".into()])
}

fn map_imu(_: &[&str]) -> Result<Vec<String>> {
    Ok(vec!["stream on".into(), "view imu".into()])
}

fn map_status(_: &[&str]) -> Result<Vec<String>> {
    Ok(vec!["read".into()])
}

fn map_stop(_: &[&str]) -> Result<Vec<String>> {
    Ok(vec!["stream off".into()])
}

fn map_hz(a: &[&str]) -> Result<Vec<String>> {
    let n = a.first().ok_or_else(|| anyhow::anyhow!("/hz <n>"))?;
    Ok(vec![format!("stream on {n}")])
}

fn map_raw(_: &[&str]) -> Result<Vec<String>> {
    Ok(vec!["stream on raw".into()])
}

fn map_offset(a: &[&str]) -> Result<Vec<String>> {
    match a {
        ["clear"] => Ok(vec![
            "set offset.x 0".into(),
            "set offset.y 0".into(),
            "set offset.z 0".into(),
        ]),
        [x, y, z] => Ok(vec![
            format!("set offset.x {x}"),
            format!("set offset.y {y}"),
            format!("set offset.z {z}"),
        ]),
        _ => bail!("/offset <x y z|clear>"),
    }
}

fn map_selftest(a: &[&str]) -> Result<Vec<String>> {
    let which = a.first().copied().unwrap_or("xl");
    Ok(vec![format!("selftest {which}")])
}

fn map_wake(a: &[&str]) -> Result<Vec<String>> {
    let ths = a.first().copied().unwrap_or("8"); // wake.ths is 0..63 (1 LSB ~ FS_XL/64)
    Ok(vec![
        format!("set wake.ths {ths}"),
        "set inact.en 1".into(),
        "set int1.wake 1".into(),
    ])
}

fn map_tap(a: &[&str]) -> Result<Vec<String>> {
    let dbl = if a.first() == Some(&"double") { "1" } else { "0" };
    Ok(vec![
        "set tap.en 1".into(),
        format!("set tap.double {dbl}"),
        "set int1.tap 1".into(),
    ])
}

fn map_freefall(a: &[&str]) -> Result<Vec<String>> {
    let ths = a.first().copied().unwrap_or("156");
    Ok(vec![format!("set ff.ths {ths}"), "set int1.ff 1".into()])
}

fn map_tilt(_: &[&str]) -> Result<Vec<String>> {
    Ok(vec!["set tilt.en 1".into(), "set int1.tilt 1".into()])
}

fn map_orient(a: &[&str]) -> Result<Vec<String>> {
    let ang = a.first().copied().unwrap_or("60");
    Ok(vec![format!("set orient.ths {ang}"), "set int1.6d 1".into()])
}

fn map_int(a: &[&str]) -> Result<Vec<String>> {
    match a {
        [ev, on] => {
            let v = if *on == "on" { "1" } else { "0" };
            Ok(vec![format!("set int1.{ev} {v}")])
        }
        _ => bail!("/int <event> <on|off>"),
    }
}

fn map_fifo(a: &[&str]) -> Result<Vec<String>> {
    let mode = a
        .first()
        .ok_or_else(|| anyhow::anyhow!("/fifo <off|snapshot|stream>"))?;
    Ok(vec![format!("fifo {mode}")])
}

fn map_regs(_: &[&str]) -> Result<Vec<String>> {
    Ok(vec!["dump".into()])
}

fn map_reg(a: &[&str]) -> Result<Vec<String>> {
    // Validate the address is hex up front so a stray wire word (e.g. "reg get 0x0F")
    // errors out instead of being silently rewritten into a malformed register WRITE.
    match a {
        [addr] => {
            parse_addr(addr)?;
            Ok(vec![format!("reg get {addr}")])
        }
        [addr, val] => {
            parse_addr(addr)?;
            Ok(vec![format!("reg set {addr} {val}")])
        }
        _ => bail!("/reg <addr> [val]"),
    }
}

fn map_info(_: &[&str]) -> Result<Vec<String>> {
    Ok(vec!["info".into()])
}

fn map_reset(_: &[&str]) -> Result<Vec<String>> {
    Ok(vec!["reset".into()])
}

fn map_save(_: &[&str]) -> Result<Vec<String>> {
    Ok(vec!["save".into()])
}

fn map_preset(a: &[&str]) -> Result<Vec<String>> {
    match a.first().copied() {
        Some("inclinometer") => Ok(vec![
            "set xl.odr 104".into(),
            "set xl.fs 2".into(),
            "set xl.lpf2 1".into(),
            "set g.odr off".into(),
            "stream on; view angles".into(),
        ]),
        Some("imu") => Ok(vec![
            "set xl.odr 104".into(),
            "set xl.fs 2".into(),
            "set g.odr 104".into(),
            "set g.fs 250".into(),
            "stream on; view imu".into(),
        ]),
        Some("lowpower") => Ok(vec![
            "set xl.odr 12.5".into(),
            "set xl.mode 1".into(),
            "set g.odr off".into(),
        ]),
        Some("motion") => Ok(vec![
            "set wake.ths 8".into(),
            "set inact.en 1".into(),
            "set tilt.en 1".into(),
            "set ff.ths 156".into(),
            "set int1.wake 1".into(),
            "set int1.tilt 1".into(),
            "set int1.ff 1".into(),
        ]),
        _ => bail!("/preset <inclinometer|imu|lowpower|motion>"),
    }
}

// --------------------------------------------------------------------------
// CATALOG
// --------------------------------------------------------------------------

pub static CATALOG: &[Command] = &[
    // ── data/view (hidden from the browser — panels are always live) ──────────
    Command {
        name: "/accel", args: "", desc: "ускорение X/Y/Z (mg)", hint: "stream + accel view",
        group: "data", use_: "core", cfg_key: "", help: &[], map: map_accel,
    },
    Command {
        name: "/gyro", args: "<on|off>", desc: "включить/выключить гироскоп", hint: "g.odr 104 / off",
        group: "config", use_: "useful", cfg_key: "g.odr",
        help: &[
            "Включает (on) или выключает (off) гироскоп.",
            "Для угломера гиро не нужен.",
        ],
        map: map_gyro,
    },
    Command {
        name: "/temp", args: "", desc: "температура (°C)", hint: "view temp",
        group: "data", use_: "useful", cfg_key: "", help: &[], map: map_temp,
    },
    Command {
        name: "/imu", args: "", desc: "accel+gyro+temp+статус", hint: "imu view",
        group: "data", use_: "core", cfg_key: "", help: &[], map: map_imu,
    },
    Command {
        name: "/status", args: "", desc: "флаги новых данных", hint: "read status",
        group: "data", use_: "situational", cfg_key: "", help: &[], map: map_status,
    },
    Command {
        name: "/stop", args: "", desc: "остановить поток", hint: "stream off",
        group: "data", use_: "core", cfg_key: "", help: &[], map: map_stop,
    },
    Command {
        name: "/hz", args: "<n>", desc: "частота потока телеметрии", hint: "stream on n",
        group: "data", use_: "useful", cfg_key: "", help: &[], map: map_hz,
    },
    Command {
        name: "/raw", args: "", desc: "сырые LSB вместо decoded", hint: "stream on raw (toggle)",
        group: "data", use_: "situational", cfg_key: "", help: &[], map: map_raw,
    },
    // ── config ────────────────────────────────────────────────────────────────
    Command {
        name: "/rate", args: "[accel|gyro] <Hz>", desc: "частота измерений (ODR)", hint: "set xl.odr/g.odr",
        group: "config", use_: "core", cfg_key: "xl.odr",
        help: &[
            "Частота измерений датчика (ODR), Гц.",
            "Выше — быстрее и шумнее, ниже — плавнее и",
            "экономнее. accel и gyro задаются отдельно.",
        ],
        map: map_rate,
    },
    Command {
        name: "/range", args: "<g>", desc: "диапазон accel ±2/4/8/16", hint: "set xl.fs",
        group: "config", use_: "core", cfg_key: "xl.fs",
        help: &[
            "Предел акселерометра: ±2/4/8/16 g.",
            "g ≈ сила тяжести (в покое ~1g).",
            "Меньше — точнее; для угломера лучше ±2g.",
        ],
        map: map_range,
    },
    Command {
        name: "/grange", args: "<dps>", desc: "диапазон gyro ±125..2000", hint: "set g.fs",
        group: "config", use_: "useful", cfg_key: "g.fs",
        help: &[
            "Предел гироскопа: ±125..2000 °/с (dps).",
            "Меньше — точнее на медленном вращении.",
        ],
        map: map_grange,
    },
    Command {
        name: "/filter", args: "[accel <off|on> | gyro <0..3>]", desc: "цифровой фильтр", hint: "accel LPF2 · gyro LPF1",
        group: "config", use_: "useful", cfg_key: "xl.lpf2",
        help: &[
            "Сглаживание шума: accel on/off (LPF2),",
            "gyro 0..3 (полоса). В покое стабилизирует",
            "угол, но чуть медленнее реагирует.",
        ],
        map: map_filter,
    },
    Command {
        name: "/power", args: "[accel|gyro] <hp|lp>", desc: "режим питания", hint: "xl.mode/g.mode",
        group: "config", use_: "useful", cfg_key: "xl.mode",
        help: &[
            "Питание: hp — точность (больше тока),",
            "lp — экономия батареи (чуть выше шум).",
            "accel и gyro задаются отдельно.",
        ],
        map: map_power,
    },
    // ── calibration ─────────────────────────────────────────────────────────────
    Command {
        name: "/zero", args: "", desc: "обнулить наклон", hint: "offset.x/y/z",
        group: "calib", use_: "useful", cfg_key: "",
        help: &[
            "Принять текущее положение за нуль",
            "(roll=0, pitch=0). Убирает перекос монтажа.",
        ],
        map: |_| Ok(vec![]),
    },
    Command {
        name: "/offset", args: "<x y z|clear>", desc: "user-offset вручную", hint: "offset.x/y/z",
        group: "calib", use_: "situational", cfg_key: "",
        help: &[
            "Ручная поправка нуля по X/Y/Z (clear — сброс).",
            "Датчик сам вычитает её из данных.",
        ],
        map: map_offset,
    },
    Command {
        name: "/selftest", args: "[xl|g]", desc: "self-test датчика", hint: "selftest xl|g",
        group: "calib", use_: "situational", cfg_key: "",
        help: &[
            "Встроенная проверка исправности (xl|g).",
            "pass = датчик жив и меряет.",
        ],
        map: map_selftest,
    },
    // ── detectors ───────────────────────────────────────────────────────────────
    Command {
        name: "/wake", args: "[level 0..63]", desc: "детектор движения", hint: "порог 0..63 -> evt wake",
        group: "detect", use_: "situational", cfg_key: "",
        help: &[
            "Детектор движения. Порог 0..63",
            "(0 — очень чутко, 63 — только сильное).",
            "Событие → evt wake.",
        ],
        map: map_wake,
    },
    Command {
        name: "/tap", args: "[single|double]", desc: "детектор тапа", hint: "evt tap",
        group: "detect", use_: "situational", cfg_key: "",
        help: &[
            "Детектор постукивания по корпусу",
            "(single | double). Событие → evt tap.",
        ],
        map: map_tap,
    },
    Command {
        name: "/freefall", args: "[mg]", desc: "детектор свободного падения", hint: "evt freefall",
        group: "detect", use_: "niche", cfg_key: "",
        help: &[
            "Детектор падения: при падении все оси ~0g",
            "(невесомость). Порог в mg (меньше — строже).",
            "Событие → evt freefall.",
        ],
        map: map_freefall,
    },
    Command {
        name: "/tilt", args: "", desc: "детектор наклона", hint: "evt tilt",
        group: "detect", use_: "niche", cfg_key: "",
        help: &[
            "Детектор наклона >~35° от старта.",
            "Это НЕ угол roll/pitch. Событие → evt tilt.",
        ],
        map: map_tilt,
    },
    Command {
        name: "/orient", args: "[angle]", desc: "детектор ориентации 6D", hint: "evt 6d",
        group: "detect", use_: "niche", cfg_key: "",
        help: &[
            "Детектор ориентации 6D: 6 положений",
            "(как автоповорот экрана). Порог 50/60/70/80°.",
            "Событие → evt 6d.",
        ],
        map: map_orient,
    },
    Command {
        name: "/int", args: "<event> <on|off>", desc: "маршрут события на INT1", hint: "int1.<event>",
        group: "detect", use_: "niche", cfg_key: "",
        help: &[
            "Маршрут события на ножку INT1 (on|off):",
            "wake, tap, tilt, 6d, ff, drdy.",
            "INT1 → вывод PIO0_4 (МК спит до прерывания).",
        ],
        map: map_int,
    },
    // ── buffer / recording ──────────────────────────────────────────────────────
    Command {
        name: "/fifo", args: "<off|snapshot|stream>", desc: "буфер датчика 4 КБ", hint: "fifo …",
        group: "buffer", use_: "situational", cfg_key: "",
        help: &[
            "Буфер датчика 4 КБ: копит данные, МК берёт",
            "пачкой. off | snapshot | stream.",
        ],
        map: map_fifo,
    },
    Command {
        name: "/record", args: "<имя|stop>", desc: "запись потока в .txt + .csv", hint: "CLI-side",
        group: "buffer", use_: "useful", cfg_key: "",
        help: &[
            "Пишет сырой поток (stream … compact) в два файла:",
            "<имя>.txt (сырьё как есть) + <имя>.csv (значения +",
            "3 угла: accel12/accel16/accel+gyro для Excel).",
            "Имя — путь: data/ODR_104_SMOOTH_C0/six_positions.",
            "/record stop — остановить запись.",
        ],
        map: |_| Ok(vec![]),
    },
    Command {
        name: "/watch", args: "<reg>", desc: "живой один регистр", hint: "reg get loop",
        group: "buffer", use_: "niche", cfg_key: "",
        help: &[
            "Опрашивает один регистр вживую (hex-адрес).",
            "Для отладки.",
        ],
        map: |_| Ok(vec![]),
    },
    // ── debug ─────────────────────────────────────────────────────────────────────
    Command {
        name: "/info", args: "", desc: "МК, датчик, конфигурация", hint: "info",
        group: "debug", use_: "useful", cfg_key: "",
        help: &["Показывает МК, ID датчика, прошивку и конфиг."],
        map: map_info,
    },
    Command {
        name: "/regs", args: "", desc: "дамп всех 93 регистров", hint: "dump",
        group: "debug", use_: "situational", cfg_key: "",
        help: &["Дамп всех 93 регистров датчика (адрес=значение)."],
        map: map_regs,
    },
    Command {
        name: "/reg", args: "<addr> [val]", desc: "чтение/запись регистра", hint: "reg get/set",
        group: "debug", use_: "niche", cfg_key: "",
        help: &[
            "Регистр по адресу (hex): reg 0x10 — чтение,",
            "reg 0x10 0x44 — запись. Для экспертов.",
        ],
        map: map_reg,
    },
    Command {
        name: "/reset", args: "", desc: "датчик к дефолту", hint: "reset",
        group: "debug", use_: "situational", cfg_key: "",
        help: &[
            "Сброс датчика к заводским настройкам.",
            "Несохранённое слетит (см. save).",
        ],
        map: map_reset,
    },
    // ── presets / session ─────────────────────────────────────────────────────────
    Command {
        name: "/preset", args: "<inclinometer|imu|lowpower|motion>", desc: "композитная настройка", hint: "одной командой",
        group: "preset", use_: "core", cfg_key: "",
        help: &[
            "Набор настроек одной командой:",
            "inclinometer — угломер · imu — accel+gyro ·",
            "lowpower — эконом · motion — детекторы.",
        ],
        map: map_preset,
    },
    Command {
        name: "/save", args: "", desc: "конфиг в flash МК", hint: "save",
        group: "session", use_: "useful", cfg_key: "",
        help: &[
            "Сохраняет настройки во flash МК.",
            "Иначе слетят при выключении.",
        ],
        map: map_save,
    },
    Command {
        name: "/angles", args: "", desc: "наклон roll/pitch (°)", hint: "atan2 в CLI",
        group: "data", use_: "core", cfg_key: "",
        help: &[],
        map: |_| Ok(vec![]),
    },
    Command {
        name: "/help", args: "[cmd]", desc: "справка по командам", hint: "",
        group: "session", use_: "useful", cfg_key: "",
        help: &["Наводись на команду — описание уже здесь."],
        map: |_| Ok(vec![]),
    },
    Command {
        name: "/connect", args: "[host[:port]]", desc: "подключиться", hint: "",
        group: "session", use_: "situational", cfg_key: "",
        help: &["Переподключиться к датчику."],
        map: |_| Ok(vec![]),
    },
    Command {
        name: "/disconnect", args: "", desc: "отключиться", hint: "",
        group: "session", use_: "situational", cfg_key: "",
        help: &["Отключиться (данные замрут на последних)."],
        map: |_| Ok(vec![]),
    },
    Command {
        name: "/quit", args: "", desc: "выход", hint: "",
        group: "session", use_: "core", cfg_key: "",
        help: &["Выход (то же — Ctrl+C)."],
        map: |_| Ok(vec![]),
    },
];

// --------------------------------------------------------------------------
// Public API
// --------------------------------------------------------------------------

pub fn find(name: &str) -> Option<&'static Command> {
    CATALOG.iter().find(|c| c.name == name)
}

/// Rank a command against the typed needle: lower is better.
/// 0 = exact name, 1 = name starts with needle, 2 = substring; then use_rank.
fn rank(c: &Command, needle: &str) -> (u8, u8) {
    let n = c.name.trim_start_matches('/').to_ascii_lowercase();
    let pos = if needle.is_empty() {
        2
    } else if n == needle {
        0
    } else if n.starts_with(needle) {
        1
    } else {
        2
    };
    (pos, use_rank(c.use_))
}

/// Browser groups, in display order: (group key, human label).
pub const GROUP_ORDER: &[(&str, &str)] = &[
    ("config", "настройки"),
    ("calib", "калибровка"),
    ("detect", "детекторы"),
    ("buffer", "буфер/запись"),
    ("debug", "отладка"),
    ("preset", "пресеты"),
    ("session", "сессия"),
];

/// Commands matching `prefix`, organised into ordered semantic groups.
/// Empty groups are dropped; within a group commands are ranked best-first.
pub fn grouped(prefix: &str) -> Vec<(&'static str, Vec<&'static Command>)> {
    let needle = prefix.trim_start_matches('/').to_ascii_lowercase();
    GROUP_ORDER
        .iter()
        .filter_map(|(key, label)| {
            let mut cmds: Vec<&'static Command> = CATALOG
                .iter()
                .filter(|c| {
                    c.group == *key
                        && c.name
                            .trim_start_matches('/')
                            .to_ascii_lowercase()
                            .contains(&needle)
                })
                .collect();
            if cmds.is_empty() {
                return None;
            }
            cmds.sort_by(|a, b| rank(a, &needle).cmp(&rank(b, &needle)).then(a.name.cmp(b.name)));
            Some((*label, cmds))
        })
        .collect()
}

/// The grouped commands flattened into a single list (group order). This is the
/// order the grid renders and the selection index addresses.
pub fn flat(prefix: &str) -> Vec<&'static Command> {
    grouped(prefix)
        .into_iter()
        .flat_map(|(_, cmds)| cmds)
        .collect()
}

/// Index (into `flat`) of the best-ranked match for `prefix` — what typing auto-selects.
pub fn best_index(prefix: &str) -> usize {
    let needle = prefix.trim_start_matches('/').to_ascii_lowercase();
    let f = flat(prefix);
    let mut best = 0;
    let mut best_rank = (u8::MAX, u8::MAX);
    for (i, c) in f.iter().enumerate() {
        let r = rank(c, &needle);
        if r < best_rank {
            best_rank = r;
            best = i;
        }
    }
    best
}

fn parse_addr(s: &str) -> Result<u8> {
    let s = s
        .strip_prefix("0x")
        .or_else(|| s.strip_prefix("0X"))
        .unwrap_or(s);
    u8::from_str_radix(s, 16).map_err(|_| anyhow::anyhow!("bad reg addr '{s}'"))
}

pub fn resolve(input: &str) -> Result<Resolved> {
    let mut toks = input.split_whitespace();
    let name = toks
        .next()
        .ok_or_else(|| anyhow::anyhow!("empty input"))?;
    let args: Vec<&str> = toks.collect();

    // composite commands that need runtime data or CLI-only behavior
    match name {
        "/angles" => return Ok(Resolved::Composite(CompositeKind::Angles)),
        "/zero" => return Ok(Resolved::Composite(CompositeKind::Zero)),
        "/quit" => return Ok(Resolved::Composite(CompositeKind::Quit)),
        "/disconnect" => return Ok(Resolved::Composite(CompositeKind::Disconnect)),
        "/help" => {
            return Ok(Resolved::Composite(CompositeKind::Help(
                args.first().map(|s| s.to_string()),
            )))
        }
        "/connect" => {
            return Ok(Resolved::Composite(CompositeKind::Connect(
                args.first().map(|s| s.to_string()),
            )))
        }
        "/record" => {
            let a = *args
                .first()
                .ok_or_else(|| anyhow::anyhow!("/record <имя|stop>"))?;
            if a == "stop" || a == "off" {
                return Ok(Resolved::Composite(CompositeKind::RecordStop));
            }
            return Ok(Resolved::Composite(CompositeKind::RecordStart(a.to_string())));
        }
        "/watch" => {
            let a = args
                .first()
                .ok_or_else(|| anyhow::anyhow!("/watch <reg>"))?;
            return Ok(Resolved::Composite(CompositeKind::Watch(parse_addr(a)?)));
        }
        _ => {}
    }

    let cmd =
        find(name).ok_or_else(|| anyhow::anyhow!("неизвестная команда {name}"))?;
    Ok(Resolved::Cmds((cmd.map)(&args)?))
}

// --------------------------------------------------------------------------
// Tests
// --------------------------------------------------------------------------

#[cfg(test)]
mod tests {
    use super::*;

    fn cmds(input: &str) -> Vec<String> {
        match resolve(input).unwrap() {
            Resolved::Cmds(v) => v,
            other => panic!("expected Cmds, got {other:?}"),
        }
    }

    #[test]
    fn rate_default_target_is_accel() {
        assert_eq!(cmds("/rate 104"), vec!["set xl.odr 104".to_string()]);
    }

    #[test]
    fn rate_explicit_gyro() {
        assert_eq!(cmds("/rate gyro 208"), vec!["set g.odr 208".to_string()]);
    }

    #[test]
    fn range_maps_to_xl_fs() {
        assert_eq!(cmds("/range 4"), vec!["set xl.fs 4".to_string()]);
    }

    #[test]
    fn preset_inclinometer_expands() {
        assert_eq!(
            cmds("/preset inclinometer"),
            vec![
                "set xl.odr 104".to_string(),
                "set xl.fs 2".to_string(),
                "set xl.lpf2 1".to_string(),
                "set g.odr off".to_string(),
                "stream on; view angles".to_string(),
            ]
        );
    }

    #[test]
    fn accel_starts_stream_and_view() {
        assert_eq!(
            cmds("/accel"),
            vec!["stream on".to_string(), "view accel".to_string()]
        );
    }

    #[test]
    fn zero_is_composite() {
        assert!(matches!(
            resolve("/zero").unwrap(),
            Resolved::Composite(CompositeKind::Zero)
        ));
    }

    #[test]
    fn angles_is_composite() {
        assert!(matches!(
            resolve("/angles").unwrap(),
            Resolved::Composite(CompositeKind::Angles)
        ));
    }

    #[test]
    fn watch_parses_hex_addr() {
        assert!(matches!(
            resolve("/watch 0x1e").unwrap(),
            Resolved::Composite(CompositeKind::Watch(0x1e))
        ));
    }

    #[test]
    fn unknown_command_errors() {
        assert!(resolve("/nope").is_err());
    }

    #[test]
    fn reg_read_valid_hex() {
        assert_eq!(cmds("/reg 0x0F"), vec!["reg get 0x0F".to_string()]);
        assert_eq!(cmds("/reg 0x10 0x44"), vec!["reg set 0x10 0x44".to_string()]);
    }

    #[test]
    fn reg_rejects_nonhex_addr() {
        // "reg get 0x0F" wire-style input must error, not become a malformed write
        assert!(resolve("/reg get 0x0F").is_err());
    }

    #[test]
    fn flat_substring_sorted_by_use() {
        let r = flat("ra");
        let names: Vec<&str> = r.iter().map(|c| c.name).collect();
        assert!(names.contains(&"/rate"));
        assert!(names.contains(&"/range"));
        assert!(names.contains(&"/grange"));
        // data-view commands are hidden from the palette now
        assert!(!names.contains(&"/raw"));
        // core entries come before useful
        let pos_rate = names.iter().position(|n| *n == "/rate").unwrap();
        let pos_grange = names.iter().position(|n| *n == "/grange").unwrap();
        assert!(pos_rate < pos_grange);
    }

    #[test]
    fn exact_match_ranks_before_substring() {
        // typing "range" should put /range above /grange (which only contains it)
        let r = flat("range");
        let names: Vec<&str> = r.iter().map(|c| c.name).collect();
        let pos_range = names.iter().position(|n| *n == "/range").unwrap();
        let pos_grange = names.iter().position(|n| *n == "/grange").unwrap();
        assert!(pos_range < pos_grange, "exact /range must rank before /grange");
    }

    #[test]
    fn empty_needle_shows_core_first() {
        let r = flat("");
        // first entry must be a core command (use_ == core)
        assert_eq!(r.first().map(|c| c.use_), Some("core"));
        // data-group commands stay hidden
        assert!(!r.iter().any(|c| c.group == "data"));
        // best_index points at a real command
        assert!(best_index("") < r.len());
    }

    #[test]
    fn grouped_has_semantic_groups() {
        let g = grouped("");
        let labels: Vec<&str> = g.iter().map(|(l, _)| *l).collect();
        assert!(labels.contains(&"настройки"));
        assert!(labels.contains(&"детекторы"));
        // every group is non-empty and excludes data-view commands
        assert!(g.iter().all(|(_, c)| !c.is_empty()));
        assert!(g.iter().all(|(_, c)| c.iter().all(|x| x.group != "data")));
    }
}
