# Custom Gamepad

A fully custom wireless gamepad built from scratch on an **ESP32-S3**:

- **Custom 4-layer PCB** (`hardware/`) — **Ready for Production**
- **100% 3D printed** enclosure and mechanical parts (`hardware/mcad/`)
- **Custom C++ firmware** (`firmware/`) — *In Progress*

<div align="center">
<table>
  <tr>
    <td align="center">
      <img src="hardware/mcad/images/front_view.png" alt="Front view" width="320"><br>
      <em>Front view</em>
    </td>
    <td align="center">
      <img src="hardware/mcad/images/back_view.png" alt="Back view" width="320"><br>
      <em>Back view</em>
    </td>
  </tr>
</table>
</div>

---

## Project Status

| Subsystem | Status | Notes |
| :--- | :--- | :--- |
| **PCB Design** | Ready for production | 4-layer FR4 board (`F.Cu` / `GND` / `PWR` / `B.Cu`). Manufacturing outputs (Gerbers, BOM, Pick & Place, IPC netlist) are generated in [`hardware/gamepad/production/`](hardware/gamepad/production/). |
| **Enclosure (MCAD)** | In progress | 3D-printed shell and mechanical references in [`hardware/mcad/`](hardware/mcad/). |
| **Firmware** | Early prototyping | ESP-IDF C++ workspace with NimBLE initialized in [`firmware/`](firmware/). |

---

## Hardware Overview

The custom PCB is designed around the **ESP32-S3-WROOM-1-N8** module and includes:

- **Controls:**
  - 2× dual-axis analog thumbsticks (`RKJXV1224005`) with integrated push-buttons (`L3` / `R3`) and MOSFET-gated power rail (`J-on/off`) for low-power sleep.
  - 16× tactile switches: D-Pad (4), Face buttons (`A`, `B`, `X`, `Y`), Shoulders/Triggers (`L1`, `R1`, `L2`, `R2`), and System buttons (`Home`, `View`, `Menu`, `Share`).
  - On-board `RESET` and `BOOT` switches.
- **Power & Charging:**
  - USB-C receptacle with ESD protection (`USBLC6-2SC6`), wired to ESP32-S3 native USB (`D+`/`D-`).
  - Single-cell Li-Po battery input (`Molex PicoBlade`) with `MCP73831` charger (`CH_STAT` feedback to MCU) and automatic USB/battery power-path switching.
  - `TPS63001` buck-boost converter providing a stable 3.3V rail across the full battery discharge range.
- **Feedback:**
  - Common RGB status LED driven by the MCU for connection, mode, and charging indication.

---

## System Block Diagram

High-level overview of how hardware and firmware fit together:

```mermaid
flowchart LR
    PWR["Power\nUSB-C / Li-Po → 3.3V"] --> MCU
    IN["Inputs\n18 Buttons + 2 Joysticks"] --> MCU["ESP32-S3\nInput Processing → HID Report"]
    MCU <-->|"BLE / USB-C"| HOST["Host\nPC / Console / Mobile"]
    MCU --> LED["RGB LED"]
```

---

## Planned Firmware Architecture & Libraries

The firmware will be written in **C++** on top of **ESP-IDF** and **FreeRTOS**.

### External Libraries

| Library | Purpose |
| :--- | :--- |
| [`h2zero/esp-nimble-cpp`](https://components.espressif.com/components/h2zero/esp-nimble-cpp) | Lightweight C++ wrapper for the NimBLE stack — used to implement **BLE HID over GATT (HOGP)**, pairing/bonding, and Battery/Device Info services. |
| [`espressif/esp_tinyusb`](https://components.espressif.com/components/espressif/esp_tinyusb) | Native USB-OTG **USB HID** gamepad support over the USB-C port for wired play. |

### Built-in ESP-IDF Drivers & Components

Standard ESP-IDF peripheral APIs and system components used under our own gamepad logic:

| ESP-IDF Component | Purpose |
| :--- | :--- |
| **FreeRTOS** | Task scheduling, queues/notifications, and timers. |
| **`driver/gpio`** | Low-level pin configuration (internal pull-ups, `CH_STAT` input, joystick power-gating MOSFET control). |
| **`esp_adc`** | Reading the 4 analog joystick axes (`J1X`, `J1Y`, `J2X`, `J2Y`) with factory eFuse calibration. |
| **`driver/ledc`** | Hardware PWM channels for driving the RGB status LED. |
| **`nvs_flash`** | Non-volatile flash storage required by BLE for saving paired/bonded host keys across reboots (and optionally joystick calibration offsets). |
| **`esp_sleep` / `esp_pm`** | Light/deep sleep management and wake-on-button after inactivity. |

### Key Firmware Building Blocks

1. **Input Acquisition & Conditioning** — Custom button polling & software debouncing; joystick ADC sampling, center calibration, deadzone filtering, and smoothing.
2. **HID Report Descriptor & Mapper** — Pack the button bitmask, D-Pad hat switch, and analog axes into a standard HID Gamepad Input Report, sending updates on state change (or at a fixed polling rate).
3. **Dual-Mode HID Transport (BLE + USB)** — Wireless BLE HID over GATT (`esp-nimble-cpp`) with pairing/reconnection, and wired USB HID over USB-C (`esp_tinyusb`).
4. **Power & Status Management** — Monitor inactivity to cut power to the joystick potentiometers and enter sleep; read `CH_STAT` and drive the RGB LED to indicate pairing, connected, low-battery, and charging states.

---

## Repository Structure

```text
custom-gamepad/
├── hardware/
│   ├── gamepad/            # KiCad schematic, 4-layer PCB layout, and production files
│   ├── mcad/               # 3D enclosure models (STEP) and PCB outline DXFs
│   └── models/             # 3D component models
├── firmware/               # ESP-IDF C++ firmware project
└── docs/                   # Additional documentation
```
