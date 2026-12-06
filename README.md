# reTerminal E1002 Hong Kong Weather & TKO Commute Display

A standalone, battery-powered ESP32-S3 firmware for the **Seeed Studio reTerminal E1002** (7.3" 6-color Spectra 6 e-Paper, `800×480`) tailored for daily life and commuting in **Tseung Kwan O (將軍澳), Hong Kong**.

Runs completely standalone over Wi-Fi (no Home Assistant or external server required), featuring a Traditional Chinese (`繁體中文`) UI, deep-sleep power management, top-button interactive navigation, and an iPhone-friendly captive Wi-Fi setup portal.

---

## Features

### 4 Interactive Pages (Bottom 4-Tab Bar)
1. **`港鐵巴士` (MTR & Bus Arrivals — Tseung Kwan O Station)**
   - **Right Half — MTR Tseung Kwan O Station (`TKL-TKO`):** Next 3 trains with destinations & countdowns for **Platform 1** (`往 寶琳/康城`) and **Platform 2** (`往 北角/調景嶺`), plus automatic delay (`延誤`) and service interruption (`status != 1`) alert banners.
   - **Left Half — Bus Real-Time / Scheduled ETAs (Next 2 Departures):**
     - **KMB `296D`** → 九龍站 (`唐明街公園`)
     - **Citybus `793`** → 蘇屋 (`將軍澳天主教小學`)
     - **Citybus `796P`** → 尖沙咀東 (`TKO Spot / 唐明街公園`)
     - Highlights arrivals **under 10 minutes in Red** (accounting for ~10 min walking time to the stops), labels un-departed KMB scheduled buses as **`未開車`**, and shows a color-coded **`將隧`** (TKO Tunnel) congestion pill next to `九巴/城巴`.
   - **Bottom Strip:** Live outdoor/indoor temperature & tomorrow summary.
2. **`隧道交通` (HK Road-Sign Tunnel Travel Times)**
   - Authentic Hong Kong green/blue expressway road-sign cards showing live HK Transport Department journey times & congestion colors (`暢順` / `繁忙` / `擠塞` + `★ 最快路線` badge) from TKO (`N11` / `N13` / `N08`):
     - **Route 6:** 將軍澳—藍田隧道 (`TKOLTT`)
     - **Route 7:** 將軍澳隧道 (`TKOT`)
     - **Route 2:** 東區海底隧道 (`EH`)
3. **`天氣主頁` (Current Weather, Sunrise/Sunset, Next 6 Hours & Indoor Sensor)**
   - Live district outdoor temperature (`將軍澳`), humidity, UV index, and active warnings from the **Hong Kong Observatory (HKO)**.
   - Official HKO **Today's Sunrise & Sunset** (`今日日出 / 今日日落`).
   - **Indoor temperature & humidity** from the onboard **SHT40** sensor with comfort badge (`舒適` / `潮濕` / `乾燥` / `偏熱` / `偏涼`).
   - **Tomorrow's forecast** + **Next 6 Hours hour-by-hour forecast** (weather icon, condition, rain probability %, temperature).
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
| **Left (`←`)** | `GPIO 5` | Move one tab left |
| **Middle (`→`)** | `GPIO 4` | Move one tab right |
| **Right Green (`↻`)** | `GPIO 3` | Short press: refresh current tab · Hold **~2.5s**: open `E1002-Setup` Wi-Fi portal |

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
│   ├── main.cpp             # Deep sleep, EXT1 button wake, RTC/NTP sync & page router
│   ├── ui_common.*          # Header status bar, 4-tab bar, weather icons, setup screen
│   ├── ui_traffic.*         # HK road-sign tunnel travel time screen
│   ├── ui_transit.*         # MTR TKO Station & KMB/Citybus ETA screen
│   ├── ui_weather.*         # Weather Main (sunrise/sunset, 6h) & 5-Day Forecast screens
│   └── wifi_portal.*        # Captive portal web UI & NVS config storage
├── tools/
│   └── build_fonts.py       # Font pack generator using Noto Sans TC + Pillow
├── partitions_16mb.csv      # 16 MB partition table (OTA + 9.8 MB LittleFS)
└── platformio.ini           # PlatformIO config for Seeed XIAO ESP32-S3 (OPI PSRAM)
```

## License
MIT License — see [LICENSE](LICENSE).
