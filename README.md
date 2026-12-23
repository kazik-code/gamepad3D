# Custom Gamepad (`smallgamepad`)

A fully custom wireless & wired game controller built from scratch around an **ESP32-S3** — custom 4-layer PCB, support-free 3D-printed FDM enclosure, and modular C/C++ firmware on ESP-IDF.

<div align="center">
<table>
  <tr>
    <td width="50%" align="center">
      <img src="docs/images/case_front.jpg" alt="Front view" width="100%"><br>
      <em>Front view (updated NW Home button &amp; SMD LED pinhole)</em>
    </td>
    <td width="50%" align="center">
      <img src="docs/images/case_back.png" alt="Back view" width="100%"><br>
      <em>Back view (recessed L2/R2, M3/M2 cold-fastened hardware)</em>
    </td>
  </tr>
</table>
</div>

---

## Project Status

We're currently at the **pre-assembly / bring-up waiting stage** — hardware design and CAD are done, the board is ordered, and firmware is actively being developed:

| Subsystem | Status | Where We Are Right Now |
| :--- | :--- | :--- |
| **Schematic & 4L PCB** | **In Production** | Full hierarchical KiCad schematic + 4-layer FR4 layout finished. Gerbers, BOM, Pick & Place, and IPC netlist exported in [`hardware/gamepad/production/`](hardware/gamepad/production/). Waiting for boards to arrive. |
| **Enclosure (MCAD)** | **CAD Done — Ready to Print** | 5-component Autodesk Fusion assembly (63 solid bodies, 0 static interferences) in [`hardware/mcad/`](hardware/mcad/). Waiting for FDM test print and physical fit check. |
| **Firmware (C / C++)** | **In Progress** | DualShock 4 USB HID layer (`espressif/esp_tinyusb`) implemented in [`firmware/main/`](firmware/main/) with a synthetic test loop. Low-level C drivers (18× GPIO, 4× ADC1, `Q3` power gating, `CH_STAT`, RGB PWM) and BLE HID (`esp-nimble-cpp`) are still to be implemented and tested on real hardware. |

**Next milestones:**
- [ ] Receive & inspect fabricated 4-layer PCB
- [ ] FDM test print of top/bottom shells and buttons + fit check
- [ ] Solder & power bring-up (`3.3 V` on `TP1`, `500 mA` charging, Power Path switching, `Q3` gating)
- [ ] Implement C GPIO/ADC1 drivers, joystick calibration, BLE HID (`esp-nimble-cpp`), and Deep Sleep
- [ ] End-to-end USB & BLE testing (input lag, range, battery life)

---

## Hardware & 4-Layer PCB

The board (`99.0 × 83.3 mm`, 4-layer FR4 `1.6 mm`, `657` track segments, `482` vias, `44` unique BOM items / `62` components) fits inside the economical `100 × 100 mm` manufacturing tier.

<div align="center">
<table>
  <tr>
    <td width="50%" align="center">
      <img src="docs/images/pcb_3d_top.jpg" alt="PCB 3D Top" width="100%"><br>
      <em>Top side (<code>F.Cu</code>): switches, USB-C, SMD RGB LED, <code>Q3</code> gating</em>
    </td>
    <td width="50%" align="center">
      <img src="docs/images/pcb_3d_bot.jpg" alt="PCB 3D Bottom" width="100%"><br>
      <em>Bottom side (<code>B.Cu</code>): ESP32-S3, power section, <code>J3</code>, <code>L2/R2</code>, <code>TP1/TP2</code></em>
    </td>
  </tr>
</table>
</div>

### Key Design Choices
- **Direct 18× GPIO buttons (no diode matrix):** `ESP32-S3-WROOM-1-N8` had enough free GPIOs to drop the 4×4 matrix and 16 diodes, giving much cleaner PCB routing, fewer BOM parts, and true hardware NKRO.
- **Buck-Boost over LDO (`TPS63001DRCR`):** Replaced a linear `3.3 V` LDO with a high-efficiency buck-boost (`88–95%`, `1.8–5.5 V` input) so the controller stays rock-solid across the entire Li-Po discharge curve (`4.2 V → 3.0 V`) without brownouts during BLE TX spikes.
- **Power Path (`AN1149`):** `Q2` (`AO3401A`) + `D19` (`SS34`) isolates the battery when USB-C is plugged in, allowing safe wired play + proper charge termination on `MCP73831` (`500 mA`, `R1 = 2 kΩ`).
- **Joystick Power Gating (`Q3`):** A dedicated `AO3401A` P-MOSFET (`GPIO35`) cuts quiescent current through the four `ALPS RKJXV1224005` potentiometers during sleep.
- **USB-C ESD & Charge Feedback:** `USBLC6-2SC6` protects native USB `D+`/`D-` and `VBUS`; a `10 kΩ / 15 kΩ` divider scales `MCP73831` `STAT` (`5 V → 3.0 V`) safely into `GPIO15` (`CH_STAT`).

<details>
<summary><strong>Power Subsystem Flow Diagram (click to expand)</strong></summary>

```mermaid
flowchart TB
    USB["USB-C (J1) + ESD Protection (U3 USBLC6-2SC6)<br/>5V VBUS · CC1/CC2 5.1k · Native USB D+/D-"]

    CHG["Li-Po Charging &amp; Battery<br/>MCP73831 (500 mA CC/CV) ⇄ Li-Po 1S (J3 PicoBlade)<br/>CH_STAT (R5/R6 → 3.0V) → GPIO15"]
    PP["Automatic Power Path (AN1149)<br/>Q2 (AO3401A) + D19 (SS34)<br/>Seamless USB / Battery switching"]

    BB["3.3V Buck-Boost Converter<br/>TPS63001DRCR (U5) + L2 (2.2 uH)<br/>Stable 3.3V across 3.0–4.7V input"]

    MCU["ESP32-S3-WROOM-1 (U1)<br/>MCU · BLE 5.0 · Native USB"]
    LED["SMD RGB LED (D2)<br/>0606 Common Anode · PWM"]
    JOY["Joystick Rail (Q3 AO3401A)<br/>Sleep power-gating (GPIO35) → 2x ALPS Sticks"]

    USB -->|"5V VBUS"| CHG
    USB -->|"5V VBUS"| PP
    CHG -->|"B+ (3.0–4.2V)"| PP
    PP -->|"V_SYS"| BB
    BB -->|"3.3V"| MCU
    BB -->|"3.3V"| LED
    BB -->|"3.3V"| JOY
```

</details>

### Key Components (Production BOM)

| Ref | Part | Package | Role |
| :--- | :--- | :--- | :--- |
| `U1` | `ESP32-S3-WROOM-1-N8` | SMD Module | Main MCU, BLE 5.0, native USB 2.0 FS, 4× `ADC1` |
| `U2` | `MCP73831-2-OT` | SOT-23-5 | Single-cell Li-Po CC/CV charger (`4.20 V`, `500 mA`) |
| `U3` | `USBLC6-2SC6` | SOT-23-6 | Low-capacitance TVS/ESD protection (`D+`, `D-`, `VBUS`) |
| `U5` | `TPS63001DRCR` | PWSON-N10 | Fixed `3.3 V` buck-boost converter (`L2 = 2.2 µH`) |
| `Q2` / `Q3` | `AO3401A` | SOT-23 | P-MOSFETs: Power Path isolation (`Q2`) & joystick power gating (`Q3`) |
| `D19` | `SS34` | SMA | Schottky diode for USB power path & reverse-current blocking |
| `D2` | `19-237/R6GHBHC-A01/2T` | SMD 0606 | Common-anode RGB status LED (PWM via `R10/R12/R11`) |
| `J1` / `J3` | `TYPE-C-31-M-12` / `53261-0271` | SMD | USB-C receptacle (`5.1 kΩ` CC1/CC2) & Molex PicoBlade battery header |
| `JOY1/2` | `ALPS RKJXV1224005` | THT | Dual-axis analog thumbsticks with integrated `L3`/`R3` switches |

<details>
<summary><strong>4-Layer PCB Copper Stackup (click to expand)</strong></summary>
<br>
<div align="center">
<table>
  <tr>
    <td width="50%" align="center"><img src="docs/images/pcb_fcu.png" alt="F.Cu" width="100%"><br><em><code>F.Cu</code> + <code>F.SilkS</code> (277 segments)</em></td>
    <td width="50%" align="center"><img src="docs/images/pcb_in1.png" alt="In1.Cu" width="100%"><br><em><code>In1.Cu</code> (solid GND plane + RF keepout)</em></td>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="docs/images/pcb_in2.png" alt="In2.Cu" width="100%"><br><em><code>In2.Cu</code> (59 segments, USB D+/D- pair)</em></td>
    <td width="50%" align="center"><img src="docs/images/pcb_bcu.png" alt="B.Cu" width="100%"><br><em><code>B.Cu</code> + <code>B.SilkS</code> mirrored (321 segments)</em></td>
  </tr>
</table>
</div>
</details>

<details>
<summary><strong>KiCad Schematics: Root, Power &amp; Inputs (click to expand)</strong></summary>
<br>
<p align="center">
  <img src="docs/images/sch_root.png" alt="Root Schematic" width="760"><br>
  <em>Root sheet (<code>gamepad.kicad_sch</code>) with 22-signal <code>INPUTS BUS</code></em>
</p>
<p align="center">
  <img src="docs/images/sch_power.png" alt="Power Schematic" width="760"><br>
  <em>Power sheet (<code>power.kicad_sch</code>): USB-C, ESD, MCP73831, Power Path, TPS63001</em>
</p>
<p align="center">
  <img src="docs/images/sch_inputs.png" alt="Inputs Schematic" width="760"><br>
  <em>Inputs sheet (<code>inputs.kicad_sch</code>): 16 tactile switches + dual joysticks with <code>Q3</code> gating</em>
</p>
</details>

<details>
<summary><strong>ESP32-S3-WROOM-1-N8 Pinout Map (click to expand)</strong></summary>
<br>

| Group | MCU Pin | Net | Notes |
| :--- | :--- | :--- | :--- |
| **Power & System** | `3V3`, `GND`, `EN`, `GPIO0` | `VCC`, `GND`, `RESET`, `BOOT` | `3.3 V` from `TPS63001`, RC reset (`10 kΩ`, `1 µF`) |
| **Native USB** | `GPIO19`, `GPIO20` | `D-`, `D+` | USB 2.0 FS via `USBLC6-2SC6` |
| **Power / LED** | `GPIO15`, `GPIO35` | `CH_STAT`, `J-on/off` | Charger status (`3.0 V` div), `Q3` gate control |
| **RGB LED** | `GPIO42`, `GPIO9`, `GPIO3` | `LED R / G / B` | LEDC PWM (`150 Ω` / `47 Ω` / `33 Ω`) |
| **Analog Axes** | `GPIO1`, `GPIO2`, `GPIO6`, `GPIO7` | `J2Y`, `J2X`, `J1Y`, `J1X` | `ADC1` channels (`CH0/1/5/6`) + `10 nF` RC filters |
| **D-Pad** | `GPIO17`, `GPIO4`, `GPIO5`, `GPIO16` | `SW_D_UP / D / L / R` | Active-low (internal pull-up) |
| **Face Buttons** | `GPIO40`, `GPIO39`, `GPIO47`, `GPIO48` | `SW_A / B / X / Y` | Active-low |
| **Shoulders / L3R3** | `GPIO10`, `GPIO21`, `GPIO8`, `GPIO38`, `GPIO18`, `GPIO41` | `L1`, `R1`, `L2`, `R2`, `J1S`, `J2S` | Angled `L1/R1`, rear `L2/R2`, stick clicks |
| **System** | `GPIO12`, `GPIO11`, `GPIO13`, `GPIO14` | `HOME`, `VIEW`, `SHARE`, `MENU` | `GPIO12` (`HOME`) is RTC GPIO for Deep Sleep wake |

</details>

---

## 3D-Printed Enclosure (MCAD)

Designed in **Autodesk Fusion** (`5` sub-assemblies, `63` solid bodies, `0` static collisions) specifically for **support-free FDM printing** (`0.4 mm` nozzle, PLA+/PETG):
- **Cold-fastened M3/M2 hardware:** 4× `M3×25 DIN 912` screws from the back into captive `M3 DIN 562` square nuts (clean front face with zero visible screws), plus 7× `M2×16` PCB mounting screws with hex nut pockets.
- **Support-free geometry:** flat bottom shell backplane (`Z = -17.0 mm`) with `45°` chamfered pockets for recessed `L2/R2` triggers.
- **Tactile details:** anti-rotation ribs on `ABXY` caps, compliant cantilevered `L1/R1` bumpers, embossed `NW` Home button, and a discrete LED pinhole aligned over the `0606` SMD RGB LED.

<details>
<summary><strong>Enclosure Interior Details (click to expand)</strong></summary>
<br>
<div align="center">
<table>
  <tr>
    <td width="50%" align="center"><img src="docs/images/case_top_inside.png" alt="Top Shell Inside" width="100%"><br><em>Top shell interior: <code>DIN 562</code> pockets &amp; button guides</em></td>
    <td width="50%" align="center"><img src="docs/images/case_bottom_inside.png" alt="Bottom Shell Inside" width="100%"><br><em>Bottom shell interior: Li-Po bay (<code>51×35 mm</code>) &amp; M2/M3 bosses</em></td>
  </tr>
</table>
</div>
</details>

---

## Firmware Architecture (C / C++ / ESP-IDF)

Built on **ESP-IDF** and **FreeRTOS** with a clean split between **C** for low-level peripheral drivers (GPIO, ADC1, LEDC, power management) and **C++** for state abstraction, HID report mapping, and dual-mode USB/BLE transports:

<details>
<summary><strong>4-Layer Firmware Architecture Diagram (click to expand)</strong></summary>

```mermaid
flowchart TB
    subgraph L1["1. HARDWARE LAYER"]
        HW_G["18x Buttons<br/>(A/B/X/Y, D-Pad, L1–R3, System)"]
        HW_A["2x Analog Joysticks<br/>(X/Y axes: J1, J2)"]
        HW_P["SMD RGB LED &amp; Power<br/>(CH_STAT, J-on/off, D2)"]
    end

    subgraph L2["2. DRIVERS &amp; ACQUISITION (C, Core 1)"]
        ACQ_G["GPIO Polling<br/>+ eager debouncing"]
        ACQ_A["ADC1 Sampling<br/>averaging, calibration, deadzone"]
        PM["Power &amp; LED Manager<br/>Deep Sleep, wake GPIO12, NVS"]
    end

    subgraph L3["3. LOGIC &amp; HID MAPPING (C++)"]
        STATE["Controller State &amp; Mapper (ds4::State / ds4::Buttons)<br/>Axis scaling (-128..127 → 0..255), D-Pad Hat Switch (SOCD neutral), 6-bit counter"]
    end

    subgraph L4["4. DUAL-MODE HID TRANSPORT (C++, Core 0)"]
        USB["USB HID (DualShock 4)<br/>espressif/esp_tinyusb<br/>Report 0x01 (63 B), 0x05, Feature 0x02/12/A3"]
        BLE["BLE HID (HOGP)<br/>NimBLE / esp-nimble-cpp<br/>GATT 0x1812, NVS bonding"]
    end

    HOST["External Host: PC / Console / Mobile"]

    HW_G --> ACQ_G --> STATE
    HW_A --> ACQ_A --> STATE
    HW_P --> PM -.-> STATE
    STATE --> USB --> HOST
    STATE --> BLE --> HOST
```

</details>

### Current Implementation vs. Planned Modules
- **Implemented (`firmware/main/`):**
  - `ds4::Gamepad`, `ds4::State`, `ds4::Buttons` C++ API ([`ds4_gamepad.hpp`](firmware/main/ds4_gamepad.hpp), [`ds4_gamepad.cpp`](firmware/main/ds4_gamepad.cpp)) cleanly isolating TinyUSB & raw descriptors ([`ds4_descriptors.hpp`](firmware/main/ds4_descriptors.hpp)).
  - DualShock 4 USB HID emulation via [`espressif/esp_tinyusb`](https://components.espressif.com/components/espressif/esp_tinyusb) (63-byte Input Report `0x01`, SOCD-neutral D-Pad hat switch encoding, Feature Reports `0x02`/`0x12`/`0xA3`, stub for Output Report `0x05`).
- **In Progress / Pending Hardware Bring-Up:**
  - Low-level **C** acquisition layer (`driver/gpio`, `esp_adc` with eFuse calibration, `driver/ledc` RGB PWM, `Q3` joystick power-gating, `CH_STAT` reading, and `esp_sleep` Deep Sleep wake on `GPIO12`).
  - Wireless **BLE HID (HOGP)** transport using [`h2zero/esp-nimble-cpp`](https://components.espressif.com/components/h2zero/esp-nimble-cpp) + `nvs_flash` bonding.

---

## Repository Structure

```text
custom-gamepad/
├── hardware/
│   ├── gamepad/            # KiCad schematics, 4-layer PCB layout, custom title block, production/
│   ├── mcad/               # Autodesk Fusion 3D enclosure STEP & PCB outline DXFs
│   └── models/             # 3D component STEP models & footprints
├── firmware/               # ESP-IDF C/C++ firmware project (TinyUSB DS4 HID + upcoming drivers)
└── docs/
    ├── images/             # README renders, schematics & 4-layer PCB exports
    └── report_etap3/       # LaTeX project report & figures
```

---

**Authors:** Jakub Wąsowicz & Jakub Nowik
