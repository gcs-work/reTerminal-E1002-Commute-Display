# reTerminal E1002 Hong Kong Weather & TKO Commute Display

A standalone, battery-powered ESP32-S3 firmware for the **Seeed Studio reTerminal E1002** (7.3" 6-color Spectra 6 e-Paper, `800×480`) tailored for daily life and commuting in **Tseung Kwan O (將軍澳), Hong Kong**.

Runs completely standalone over Wi-Fi (no Home Assistant or external server required), featuring a Traditional Chinese (`繁體中文`) UI, NTP-synced hardware RTC, deep-sleep power management, 1-second multi-press tab jumping, and an iPhone-friendly captive Wi-Fi setup portal.

---

## Features

### Global Top Status Bar
- Displays live **HKT date/time** (synchronized via SNTP + `PCF8563` RTC on every refresh), compact **Wi-Fi logo** (**Green** = online & data OK, **Yellow + `!`** = Wi-Fi OK / fetch error, **Red + `X`** = disconnected), and **battery percentage/icon**.
- Eliminates redundant page labels during normal conditions and only surfaces urgent **alert pills** across all tabs when needed: **`將隧 繁忙/擠塞`**, **`將藍隧道 繁忙/擠塞`**, and **`港鐵延誤/服務受阻`**.

### 4 Interactive Pages (Bottom 4-Tab Bar)
1. **`港鐵巴士` (MTR Service Status & Bus ETAs — 3×2 Grid)**
   - **Top-Right — MTR Tseung Kwan O & Connected Lines (`TKL-TKO`, `KTL-TIK`, `ISL-NOP`):**
     - Monitors real-time service status across **Tseung Kwan O Line (`將軍澳線`)**, **Kwun Tong Line (`觀塘線`)**, and **Island Line (`港島線`)**, highlighting genuine disruptions or delays in Red/Yellow while cleanly showing **`已收車` / `未開出`** during nightly `NT-204` non-service hours.
     - Automatically switches to show **First Train** times (`01:30–06:19`) before service starts and **Last Train** times (`22:00–01:29`) at night for `往 北角`, `往 寶琳`, and `往 康城` from TKO Station alongside live line status pills.
   - **Bus Routes with Real-Time / Scheduled ETAs (Next 2 Departures):**
     - **Top-Left — KMB `290E`** → 荃灣西站 (`將軍澳中心` · via 葵芳・大窩口・荃灣 · **`將藍`**)
     - **Middle-Left — KMB `296D`** → 九龍站 (`唐明街公園` · via 佐敦・尖沙咀・柯士甸 · **`將隧`**)
     - **Middle-Right — Citybus `796P`** → 尖沙咀東 (`將軍澳站` · via 佐敦・尖沙咀 · **`將隧`**)
     - **Bottom-Left — Citybus `793`** → 蘇屋 (`彩明苑彩貴閣` · via 九龍灣・九龍城・旺角・深水埗 · **`將隧`**)
     - **Bottom-Right — Citybus `795X`** → 蘇屋 (`TKO Spot (唐明街)` · via 油麻地・旺角・美孚・長沙灣 · **`將隧`**)
     - Highlights arrivals **under 10 minutes in Red** (accounting for ~10 min walking time to the stops), labels un-departed KMB scheduled buses and first-stop (`seq == 1`) Citybus departures as **`未開車`**, and shows color-coded **`將隧`** (TKO Tunnel) or **`將藍`** (TKO–Lam Tin Tunnel) congestion badges next to `九巴/城巴`.
   - **Bottom Mini Weather Strip:** Active HKO **`警告`** pill (when in force), outdoor station weather, indoor temperature + **`濕度`**, and tomorrow's temperature range + forecast summary.
2. **`隧道交通` (HK Road-Sign Tunnel Travel Times)**
   - Authentic Hong Kong **Expressway Green** / **Trunk-Road Blue** directional signboards showing live HK Transport Department journey times (`分鐘`) and uniform status colors (**Green `暢順`** / **Yellow `繁忙`** / **Red `擠塞`** + `★ 最快路線` badge) from TKO (`N11` / `N13` / `N08`):
     - **Route 6:** 將軍澳—藍田隧道 (`TKOLTT`)
     - **Route 7:** 將軍澳隧道 (`TKOT`)
     - **Route 2:** 東區海底隧道 (`EH`)
   - **Bottom Mini Weather Strip:** Same unified warning + outdoor/indoor/tomorrow strip.
3. **`天氣主頁` (50% / 50% Current Weather, Sunrise/Sunset, Next 6 Hours & Indoor Sensor)**
   - **Left Column (50%):** Live HKO district weather (`將軍澳`), relative humidity, UV index, official **Today's Sunrise & Sunset** (`今日日出 / 今日日落`), active warnings, and **indoor SHT40** temperature, humidity, and comfort badge (`舒適` / `潮濕` / `乾燥` / `偏熱` / `偏涼`).
   - **Right Column (50%):** **Tomorrow's forecast** card + **Next 6 Hours hour-by-hour forecast** (`未來 6 小時逐時天氣`) with weather icon, condition, **umbrella icon + rain probability %**, **sunglasses-sun icon + hourly UV index**, and temperature.
4. **`五天預報` (5-Day Forecast & System Diagnostics)**
   - 5-day HKO forecast cards (temp range, humidity, rain probability, summary) + Wi-Fi RSSI, battery voltage/percentage, and JTIS station diagnostics.

---

## Automatic Time-Based Schedule

*(HK Working Days = Mon–Fri excluding gazetted Hong Kong public holidays cached weekly from `1823.gov.hk`)*

| Time Window (HKT) | Active Page | Refresh Interval |
| :--- | :--- | :--- |
| **Working Days `07:45 – 08:45`** | `隧道交通` (Tunnel Road Signs) | Every **5 min** |
| **Working Days `08:45 – 09:30`** | `港鐵巴士` (TKO MTR & Buses) | Every **5 min** |
| **Normal Hours (`:00 – :29`)** | `天氣主頁` (Weather Main) | Every **30 min** (switches at `:30`) |
| **Normal Hours (`:30 – :59`)** | `五天預報` (5-Day Forecast) | Every **30 min** (switches at `:00`) |
| **Manual `港鐵巴士` Viewing** | Stays on `港鐵巴士` | Every **5 min** until switched or rush transition |

---

## Top Physical Button Controls

The reTerminal E1002 wakes directly from ESP32-S3 deep sleep (`EXT1`) on any top button press (ordered left-to-right facing the display):

| Physical Button | GPIO | Action |
| :--- | :--- | :--- |
| **Left (`←`)** | `GPIO 5` | Move one tab left (press again within 1s to jump multiple tabs) |
| **Middle (`→`)** | `GPIO 4` | Move one tab right (press again within 1s to jump multiple tabs) |
| **Right Green (`↻`)** | `GPIO 3` | Short press: refresh current tab (or confirm jump immediately) · Hold **~2.5s**: open `E1002-Setup` Wi-Fi portal |

---

## Hardware & Pin Mapping (Seeed Studio reTerminal E1002)

| Peripheral | Details / Pins |
| :--- | :--- |
| **MCU & Memory** | ESP32-S3R8, 8 MB OPI PSRAM, 32 MB Flash (16 MB partition layout used) |
| **Display** | 7.3" 6-Color Spectra 6 (`GDEP073E01` / `ED2208`, `800×480`) · `SCK=7`, `MOSI=9`, `CS=10`, `DC=11`, `RST=12`, `BUSY=13` |
| **Sensors & RTC** | I²C (`SDA=19`, `SCL=20`) · `SHT40` (`0x44`), `PCF8563` RTC (`0x51`) |
| **Battery Monitor** | `ADC=GPIO 1` (1:2 divider), `EN=GPIO 21` |
| **LED & Buzzer** | Green LED `GPIO 6` (active-LOW), Passive Buzzer `GPIO 45` |

---

## Open Data Sources (No API Keys Required)

- **Hong Kong Observatory (HKO):** `rhrread`, `fnd`, and `SRS` (`data.weather.gov.hk`)
- **Hong Kong Transport Department:** Journey Time Indicators v2 (`resource.data.one.gov.hk/td/jss/Journeytimev2.xml`)
- **Hong Kong 1823 Public Holidays:** `www.1823.gov.hk/common/ical/tc.json`
- **MTR Next Train API:** `rt.data.gov.hk/v1/transport/mtr/getSchedule.php`
- **KMB / Citybus ETA APIs:** `data.etabus.gov.hk` & `rt.data.gov.hk/v2/transport/citybus`
- **Open-Meteo:** Hourly 6h weather forecast for Tseung Kwan O (`api.open-meteo.com`)

---

## Build & Flash (PlatformIO)

### Prerequisites
- [PlatformIO Core](https://platformio.org/install/cli) (`pio`)
- Python 3 + `Pillow` (only needed if rebuilding `data/fonts.bin`)

### 1. Upload the LittleFS Traditional Chinese Font Pack
A pre-built `data/fonts.bin` (7.35 MB, full Unicode CJK `U+4E00–U+9FFF` rendered from `Noto Sans TC` in 1-bit bitmaps with PSRAM caching) is included in the repository:

```bash
pio run -t uploadfs
```

*(Optional) To regenerate `data/fonts.bin`:*
```bash
pip install pillow
python3 tools/build_fonts.py
```

### 2. Compile & Flash Firmware
> **Note:** Use `upload_speed = 115200` (already set in `platformio.ini`) for reliable flashing over the E1002 carrier board's USB-UART bridge.

```bash
pio run -t upload
```

### 3. First-Time Wi-Fi Setup
1. On first boot (or anytime by holding the **Right Green `↻` button** for ~2.5s), the device opens a Wi-Fi hotspot named **`E1002-Setup`**.
2. Connect from your phone (iPhone captive portal opens automatically, or visit `http://192.168.4.1`).
3. Choose your **2.4 GHz Wi-Fi**, enter the password, select your district (default **`將軍澳`**) and TD starting checkpoint (default **`N11` 寶邑路西行**), and save.

---

## Customizing & Repurposing This Dashboard

Although tailored out-of-the-box for Tseung Kwan O, the codebase is modular so you can adapt it to **any Hong Kong neighbourhood**—or repurpose the hardware stack for entirely different use cases:

### 1. Runtime Configuration (No Code Changes Required)
Via the **`E1002-Setup`** Wi-Fi captive portal (`src/wifi_portal.*`), you can change at any time:
- **HKO Weather District (`cfg.district`):** Any Hong Kong district supported by HKO `rhrread` (e.g., `將軍澳`, `觀塘`, `沙田`, `香港天文台`).
- **Tunnel Starting Checkpoint (`cfg.jtisLoc`):** Switch between TKO TD JTIS v2 origin IDs (`N11` 寶邑路西行, `N13` 翠嶺路東行, `N08` 寶順路南行).

### 2. Easy Source-Code Customizations
| What to Change | File & Symbol | How to Adapt |
| :--- | :--- | :--- |
| **Bus Routes & Stops** | [`fetchTransitData`](src/hk_data.cpp) | Replace any of `out.buses[0..4]` with your own **KMB** (`data.etabus.gov.hk`) or **Citybus** (`rt.data.gov.hk/v2/transport/citybus`) route number, stop ID, destination, via label, and tunnel badge index. |
| **MTR Station & Lines** | [`fetchMtrStatus`](src/hk_data.cpp), [`ui_transit.cpp`](src/ui_transit.cpp) | Swap `TKL`/`TKO`, `KTL`/`TIK`, `ISL`/`NOP` to any MTR line/station codes supported by `getSchedule.php`, and update the first/last train table in `drawMtrTrainWindow`. |
| **Tunnel Starting Points & Routes** | [`initTunnelDefaults`](src/hk_data.cpp) | Map `tunnels[0..2]` to any origin/destination IDs published in TD `Journeytimev2.xml` (e.g., Cross-Harbour, Lion Rock, Tate's Cairn, Western Harbour) along with their HK route shield numbers. |
| **Hourly Weather Coordinates** | [`fetchHourlyAndSun`](src/hk_data.cpp) | Change the Open-Meteo `latitude` & `longitude` parameters (`22.3075`, `114.2600`) to match your district. |
| **Auto-Switch Schedule** | [`computeSchedulePlan`](src/hk_holidays.cpp) | Adjust rush-hour windows (`07:45–08:45`, `08:45–09:30`), refresh intervals (`5 min` / `30 min`), or holiday rules. |

### 3. Potential Beyond Commuting
Because the firmware already provides an **ESP32-S3 deep-sleep scheduler**, **PSRAM-cached full CJK font engine (`data/fonts.bin`)**, **onboard SHT40 + RTC**, and **6-color `800×480` Spectra 6 layout primitives**, this project can also serve as a starting point for:
- **Home / Office Environmental & Energy Wall Panel:** Swap transit tabs for solar/inverter stats, Home Assistant REST entities, or air-quality (AQHI) feeds.
- **Smart Desk Calendar & Noticeboard:** Replace the morning rush pages with iCal/Google Calendar events, family reminders, or meeting-room availability signs.
- **Standalone Micro-Kiosk / Tracker:** Display stock/FX/flight boards or lab status monitors running for weeks per charge with zero external server infrastructure.

---

## Project Structure

```text
├── data/
│   └── fonts.bin            # Pre-rendered Traditional Chinese 1-bit bitmap font pack
├── src/
│   ├── app_log.h            # Dual Serial / Serial1 (USB-UART) logging macros
│   ├── board_pins.h         # reTerminal E1002 GPIO mapping
│   ├── display_driver.h     # GxEPD2 GDEP073E01 6-color driver (60s busy timeout)
│   ├── font_renderer.*      # UTF-8 decoder + LittleFS/PSRAM O(1) CJK glyph renderer
│   ├── hk_data.*            # HKO, TD JTIS v2, MTR, KMB, Citybus, Open-Meteo clients
│   ├── hk_holidays.*        # 1823 holiday cache & time-based schedule planner
│   ├── main.cpp             # Deep sleep, EXT1 button wake, multi-press jump & SNTP/RTC sync
│   ├── ui_common.*          # Header status bar (alerts + Wi-Fi logo), tab bar, mini weather strip
│   ├── ui_traffic.*         # HK road-sign tunnel travel time screen
│   ├── ui_transit.*         # 3x2 MTR status/first-last trains & KMB/Citybus ETA screen
│   ├── ui_weather.*         # 50/50 Weather Main (UV, umbrella rain%, sunrise/sunset) & 5-Day Forecast
│   └── wifi_portal.*        # Captive portal web UI & NVS config storage
├── tools/
│   └── build_fonts.py       # Font pack generator using Noto Sans TC + Pillow
├── partitions_16mb.csv      # 16 MB partition table (OTA + 9.8 MB LittleFS)
└── platformio.ini           # PlatformIO config for Seeed XIAO ESP32-S3 (OPI PSRAM)
```

## License
MIT License — see [LICENSE](LICENSE).
