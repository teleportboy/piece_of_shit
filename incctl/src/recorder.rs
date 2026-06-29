// recorder.rs — запись сырого потока для сбора данных в ДВА файла:
//   <base>.txt — сырые строки как пришли (читаемо для всех)
//   <base>.csv — колонки для Excel: ms,ax,ay,az,gx,gy,gz,t_raw,temp_c,
//                roll12,pitch12,roll16,pitch16,roll_comp,pitch_comp
// 3 угла (accel12 / accel16 / accel+gyro) считаются движком angles::AngleEngine.
use crate::angles::AngleEngine;
use crate::proto::Telemetry;
use std::fs::{self, File};
use std::io::{self, BufWriter, Write};
use std::path::Path;

pub struct Recorder {
    txt: BufWriter<File>,
    csv: BufWriter<File>,
    engine: AngleEngine,
    rows: u64,
    base: String,
}

impl Recorder {
    /// base — путь без расширения (родительские каталоги создаются автоматически).
    /// g_fs_dps — полная шкала гироскопа (для масштаба rate в комплементарном фильтре).
    pub fn create(base: &str, g_fs_dps: u32) -> io::Result<Self> {
        if let Some(parent) = Path::new(base).parent() {
            if !parent.as_os_str().is_empty() {
                fs::create_dir_all(parent)?;
            }
        }
        let txt = BufWriter::new(File::create(format!("{base}.txt"))?);
        let mut csv = BufWriter::new(File::create(format!("{base}.csv"))?);
        writeln!(
            csv,
            "ms,ax,ay,az,gx,gy,gz,t_raw,temp_c,roll12,pitch12,roll16,pitch16,roll_comp,pitch_comp"
        )?;
        Ok(Self {
            txt,
            csv,
            engine: AngleEngine::new(0.98, g_fs_dps),
            rows: 0,
            base: base.to_string(),
        })
    }

    /// Один сэмпл: raw_line -> .txt; разложенные значения + 3 угла -> .csv.
    pub fn write(&mut self, t: &Telemetry, raw_line: &str) -> io::Result<()> {
        writeln!(self.txt, "{}", raw_line.trim())?;

        let [ax, ay, az] = t.xl_mg.unwrap_or([0, 0, 0]);
        let [gx, gy, gz] = t.g_mdps.unwrap_or([0, 0, 0]);
        let t_raw = t.temp_c.unwrap_or(0.0) as i32;
        let temp_c = 25.0 + t_raw as f32 / 256.0;
        let a = self.engine.feed(t).unwrap_or_default();
        writeln!(
            self.csv,
            "{},{},{},{},{},{},{},{},{:.2},{:.2},{:.2},{:.2},{:.2},{:.2},{:.2}",
            t.ms, ax, ay, az, gx, gy, gz, t_raw, temp_c,
            a.a12.0, a.a12.1, a.a16.0, a.a16.1, a.comp.0, a.comp.1
        )?;
        self.rows += 1;
        if self.rows % 32 == 0 {
            self.flush()?; // ограничить потерю данных при внезапном закрытии ~0.3с
        }
        Ok(())
    }

    pub fn flush(&mut self) -> io::Result<()> {
        self.txt.flush()?;
        self.csv.flush()
    }

    pub fn rows(&self) -> u64 {
        self.rows
    }
    pub fn base(&self) -> &str {
        &self.base
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::proto::Telemetry;

    #[test]
    fn writes_txt_and_csv_with_angles() {
        let dir = std::env::temp_dir();
        let base = dir.join("incctl_rec_test").to_str().unwrap().to_string();
        {
            let mut r = Recorder::create(&base, 250).unwrap();
            let t = Telemetry {
                ms: 10,
                xl_mg: Some([8192, 0, 14189]),
                g_mdps: Some([0, 0, 0]),
                temp_c: Some(-1461.0),
                st: None,
                raw: true,
            };
            r.write(&t, "10 8192 0 14189 0 0 0 -1461").unwrap();
            r.flush().unwrap();
            assert_eq!(r.rows(), 1);
        }
        let txt = std::fs::read_to_string(format!("{base}.txt")).unwrap();
        assert!(txt.contains("10 8192 0 14189 0 0 0 -1461"));
        let csv = std::fs::read_to_string(format!("{base}.csv")).unwrap();
        assert!(csv.starts_with("ms,ax,ay,az,gx,gy,gz,t_raw,temp_c,roll12"));
        // ~-30° pitch на этом наклоне, temp ≈ 25 + (-1461/256) ≈ 19.3
        assert!(csv.contains("10,8192,0,14189,0,0,0,-1461,19.2"));
        std::fs::remove_file(format!("{base}.txt")).ok();
        std::fs::remove_file(format!("{base}.csv")).ok();
    }
}
