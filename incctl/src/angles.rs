// angles.rs — три способа расчёта угла из СЫРЫХ данных ISM330DLC, чтобы техлид
// сравнил их в логах:
//   A) accel 12-бит  — raw16 >> 4, atan2 (как старая прошивка на ADXL363, ±2048)
//   B) accel 16-бит  — полный raw16, atan2 (выше разрешение, тише в покое)
//   C) accel16 + gyro — комплементарный фильтр (alpha=0.98, dt из tickMs, минус gyro bias)
//
// Все методы получают СЫРЫЕ int16 (в Telemetry.xl_mg / g_mdps при raw-стриме).
use crate::proto::Telemetry;

/// roll/pitch (градусы) из вектора ускорения. atan2 инвариантен к общему множителю,
/// поэтому годятся как mg, так и сырые LSB. Плоско (z=+1g, x=y=0) -> (0,0).
fn accel_rp(x: f32, y: f32, z: f32) -> (f32, f32) {
    let roll = y.atan2(z).to_degrees();
    let pitch = (-x).atan2((y * y + z * z).sqrt()).to_degrees();
    (roll, pitch)
}

#[derive(Debug, Clone, Copy, Default, PartialEq)]
pub struct Angles3 {
    pub a12: (f32, f32),  // accel 12-бит  (roll, pitch)
    pub a16: (f32, f32),  // accel 16-бит
    pub comp: (f32, f32), // accel + gyro (комплементарный)
}

pub struct AngleEngine {
    alpha: f32,         // доверие гироскопу (0.98)
    g_dps_per_lsb: f32, // °/с на LSB (8.75/1000 для ±250 dps)
    bias_g: [f32; 3],   // gyro bias (в единицах g_mdps: LSB для raw / m°/с для decoded), вычитается
    comp_roll: f32,
    comp_pitch: f32,
    last_ms: Option<u64>,
    inited: bool,
    // авто-калибровка gyro bias: усредняем следующие bias_cal_left сэмплов (датчик в покое)
    bias_cal_left: u32,
    bias_accum: [f32; 3],
    bias_n: u32,
}

impl AngleEngine {
    /// alpha — коэффициент комплементарного фильтра (0.98);
    /// g_fs_dps — полная шкала гироскопа (125/250/500/1000/2000) для масштаба rate.
    pub fn new(alpha: f32, g_fs_dps: u32) -> Self {
        let mdps_per_lsb = match g_fs_dps {
            125 => 4.375,
            500 => 17.5,
            1000 => 35.0,
            2000 => 70.0,
            _ => 8.75, // 250 (default)
        };
        Self {
            alpha,
            g_dps_per_lsb: mdps_per_lsb / 1000.0,
            bias_g: [0.0; 3],
            comp_roll: 0.0,
            comp_pitch: 0.0,
            last_ms: None,
            inited: false,
            bias_cal_left: 0,
            bias_accum: [0.0; 3],
            bias_n: 0,
        }
    }

    /// Запустить авто-калибровку gyro bias по следующим `n` сэмплам (датчик держать
    /// в покое). Пока идёт — comp держится на акселе, не дрейфует. По завершении
    /// среднее гиро вычитается из скорости -> comp в покое сидит ровно.
    pub fn calibrate_gyro(&mut self, n: u32) {
        self.bias_cal_left = n;
        self.bias_accum = [0.0; 3];
        self.bias_n = 0;
    }

    /// Один сэмпл (raw int16 в xl_mg/g_mdps) -> все 3 угла. Продвигает comp-состояние.
    pub fn feed(&mut self, t: &Telemetry) -> Option<Angles3> {
        let [ax, ay, az] = t.xl_mg?;
        let [gx, gy, _gz] = t.g_mdps?;

        let a16 = accel_rp(ax as f32, ay as f32, az as f32);
        let a12 = accel_rp((ax >> 4) as f32, (ay >> 4) as f32, (az >> 4) as f32);

        if !self.inited {
            self.comp_roll = a16.0;
            self.comp_pitch = a16.1;
            self.last_ms = Some(t.ms);
            self.inited = true;
        }
        let dt = match self.last_ms {
            Some(prev) if t.ms > prev => (t.ms - prev) as f32 / 1000.0,
            _ => 0.0,
        };
        self.last_ms = Some(t.ms);

        // авто-калибровка gyro bias: усредняем гиро в покое; пока идёт — comp = accel
        // (не интегрируем неоткалиброванный гиро, чтобы угол не уползал).
        if self.bias_cal_left > 0 {
            self.bias_accum[0] += gx as f32;
            self.bias_accum[1] += gy as f32;
            self.bias_n += 1;
            self.bias_cal_left -= 1;
            if self.bias_cal_left == 0 && self.bias_n > 0 {
                let n = self.bias_n as f32;
                self.bias_g = [self.bias_accum[0] / n, self.bias_accum[1] / n, 0.0];
            }
            self.comp_roll = a16.0;
            self.comp_pitch = a16.1;
            return Some(Angles3 { a12, a16, comp: (self.comp_roll, self.comp_pitch) });
        }

        // gyro rate (°/с): roll вокруг оси X, pitch вокруг оси Y.
        // Поток compact/raw -> g_mdps это сырой int16 LSB -> ×(mdps/LSB)/1000.
        // Декодированный поток (TUI `read`) -> g_mdps уже в m°/с -> просто /1000.
        // Без этого живой TUI завышал бы скорость гиро в ~8.75× и comp улетал.
        let g_to_dps = if t.raw { self.g_dps_per_lsb } else { 0.001 };
        let rate_roll = (gx as f32 - self.bias_g[0]) * g_to_dps;
        let rate_pitch = (gy as f32 - self.bias_g[1]) * g_to_dps;
        self.comp_roll = self.alpha * (self.comp_roll + rate_roll * dt) + (1.0 - self.alpha) * a16.0;
        self.comp_pitch = self.alpha * (self.comp_pitch + rate_pitch * dt) + (1.0 - self.alpha) * a16.1;

        Some(Angles3 {
            a12,
            a16,
            comp: (self.comp_roll, self.comp_pitch),
        })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn sample(ms: u64, xl: [i32; 3], g: [i32; 3]) -> Telemetry {
        Telemetry { ms, xl_mg: Some(xl), g_mdps: Some(g), temp_c: Some(0.0), st: None, raw: true }
    }

    #[test]
    fn flat_is_zero() {
        let mut e = AngleEngine::new(0.98, 250);
        let a = e.feed(&sample(0, [0, 0, 16384], [0, 0, 0])).unwrap();
        assert!(a.a16.0.abs() < 0.01 && a.a16.1.abs() < 0.01);
        assert!(a.a12.0.abs() < 0.01 && a.a12.1.abs() < 0.01);
    }

    #[test]
    fn twelve_and_sixteen_agree_on_tilt() {
        // наклон ~30° по X: ax=sin30·16384, az=cos30·16384
        let mut e = AngleEngine::new(0.98, 250);
        let a = e.feed(&sample(0, [8192, 0, 14189], [0, 0, 0])).unwrap();
        assert!((a.a16.1 + 30.0).abs() < 0.5, "a16 pitch {}", a.a16.1);
        assert!((a.a12.1 + 30.0).abs() < 1.0, "a12 pitch {}", a.a12.1);
    }

    #[test]
    fn comp_static_tracks_accel() {
        // постоянный наклон, гиро=0 -> comp совпадает с accel
        let mut e = AngleEngine::new(0.98, 250);
        let mut last = e.feed(&sample(0, [8192, 0, 14189], [0, 0, 0])).unwrap();
        for i in 1..200u64 {
            last = e.feed(&sample(i * 10, [8192, 0, 14189], [0, 0, 0])).unwrap();
        }
        assert!((last.comp.1 - last.a16.1).abs() < 0.5);
    }

    #[test]
    fn comp_integrates_gyro() {
        // плоско по акселю, но gyro вращает по X (roll). За ~1с при +250dps шкале:
        // rate = 1000 LSB * 0.00875 = 8.75 °/с; comp.roll должен заметно уйти от 0.
        let mut e = AngleEngine::new(0.98, 250);
        e.feed(&sample(0, [0, 0, 16384], [1000, 0, 0])).unwrap();
        let mut last = Angles3::default();
        for i in 1..=100u64 {
            last = e.feed(&sample(i * 10, [0, 0, 16384], [1000, 0, 0])).unwrap();
        }
        assert!(last.comp.0 > 1.0, "comp roll should drift up by gyro, got {}", last.comp.0);
    }

    #[test]
    fn decoded_gyro_scaled_correctly() {
        // Декодированный поток (TUI `read`): gyro уже в m°/с, raw=false. 10°/с по roll,
        // плоский акселерометр. С ВЕРНЫМ масштабом comp дрейфует слабо (~5°); со старым
        // багом (домножение на 8.75) улетел бы за 40° — ровно то, что видел пользователь.
        let mut e = AngleEngine::new(0.98, 250);
        let decoded = |ms: u64, g: [i32; 3]| Telemetry {
            ms, xl_mg: Some([0, 0, 1000]), g_mdps: Some(g), temp_c: Some(0.0), st: None, raw: false,
        };
        e.feed(&decoded(0, [10000, 0, 0]));
        let mut last = Angles3::default();
        for i in 1..=100u64 {
            last = e.feed(&decoded(i * 10, [10000, 0, 0])).unwrap();
        }
        assert!(
            last.comp.0 > 1.0 && last.comp.0 < 12.0,
            "comp roll {} — ожидалось ~5° (баг дал бы >40)",
            last.comp.0
        );
    }
}
