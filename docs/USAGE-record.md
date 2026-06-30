# Запись данных инклинометра — incctl

Все команды запускать из:
```bash
cd ~/WORKSHOP/kobus_work/incv3-bench/incctl
```
Адрес датчика: `10.11.12.19:20003`.

## Проверка связи
```bash
python3 ../../tools/canet_stream_check.py 'stream 104 compact' 3
```
Идут строки из 8 чисел — связь есть. Пусто — проблема с кабелем/датчиком.

## Команда записи
```bash
./target/release/incctl --tcp 10.11.12.19:20003 --record <имя> --odr 208 --smooth C0 --secs <сек>
```
Пишет `data/ODR_208_SMOOTH_C0/<имя>.txt` и `.csv`. В конце — `готово: N строк`.

- `--odr 208 --smooth C0` не менять.
- Одинаковое имя затирает прошлый файл. Имя давать уникальное (свои буквы + номер).
- Во время записи к датчику подключена только одна команда. TUI и другие клиенты
  закрыть, иначе скорость ~30 вместо ~150 строк/с.

## Сценарии
Заменить `XX` на свои инициалы. Что делать с датчиком — пока идёт отсчёт секунд.

**six_positions** — класть по очереди на 6 граней, на каждой замереть ~4 с:
```bash
./target/release/incctl --tcp 10.11.12.19:20003 --record six_positions_XX --odr 208 --smooth C0 --secs 30
```

**incline_10deg** — наклонить на ~10° (подложить брусок известной высоты), держать:
```bash
./target/release/incctl --tcp 10.11.12.19:20003 --record incline_10deg_XX --odr 208 --smooth C0 --secs 15
```

**rotation_vert** — поставить вертикально, медленно крутить 360° вокруг вертикали:
```bash
./target/release/incctl --tcp 10.11.12.19:20003 --record rotation_vert_XX --odr 208 --smooth C0 --secs 20
```

**smooth** — плавно качать на ±20° вперёд-назад, без рывков:
```bash
./target/release/incctl --tcp 10.11.12.19:20003 --record smooth_XX --odr 208 --smooth C0 --secs 20
```

**gyro_test** — резкие повороты по очереди вокруг X, потом Y, потом Z:
```bash
./target/release/incctl --tcp 10.11.12.19:20003 --record gyro_test_XX --odr 208 --smooth C0 --secs 20
```

**shakes** — трясти / держать на вибрации:
```bash
./target/release/incctl --tcp 10.11.12.19:20003 --record shakes_XX --odr 208 --smooth C0 --secs 15
```

**impacts** — отдельные постукивания пальцем по датчику/столу, с паузами:
```bash
./target/release/incctl --tcp 10.11.12.19:20003 --record impacts_XX --odr 208 --smooth C0 --secs 15
```

**toss_load** — плавно поднимать-опускать без наклона:
```bash
./target/release/incctl --tcp 10.11.12.19:20003 --record toss_load_XX --odr 208 --smooth C0 --secs 20
```

## Проверка результата
`готово: N строк` — N в сотнях/тысячах (~150 строк/с, 30 с ≈ 4000–5000).
- `0 строк` — подождать 2–3 с, повторить.
- сильно меньше нормы — открыт TUI или второй клиент, закрыть и переписать.

Заглянуть в файл:
```bash
head -3 data/ODR_208_SMOOTH_C0/six_positions_XX.csv
```

## Отдать
Папку `data/` целиком (`.txt` + `.csv`).

Колонки csv:
```
ms ax ay az gx gy gz t_raw temp_c roll12 pitch12 roll16 pitch16 roll_comp pitch_comp
```
ms — время датчика, ax..az — акселерометр, gx..gz — гироскоп, temp_c — °C,
дальше угол тремя способами: акс 12-бит / акс 16-бит / акс+гиро.

## Сравнение фильтра (если попросят)
Один сценарий с разными `--smooth`: `80` мягко, `A0`, `C0` по умолчанию, `E0` резко.
Имя менять, чтоб не затирать.
