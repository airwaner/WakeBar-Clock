# WakeBar Clock

**An open-source "okay-to-wake" clock and night light for children.** *([Version française](README.md))*

> 🌐 **[Project website](https://airwaner.github.io/WakeBar-Clock/)**: overview, simulator, firmware installer · 📄 [Printable user guide (PDF, French)](docs/notice/WakeBar-Clock_notice.pdf) · 🛠️ [Build your own (French)](docs/guide-montage.md)

[![Buy me a coffee on Ko-fi](https://img.shields.io/badge/Ko--fi-Buy%20me%20a%20coffee-FF5E5B?logo=ko-fi&logoColor=white)](https://ko-fi.com/airwaner)

![WakeBar Clock in a child's room at night: red bar, the child is asleep](docs/img/photo-nuit.jpg)

### "Can I get up now?" — the bar answers.

Children who cannot read the time yet see **how far along their night is** on a light bar:

- **red**: night time, keep sleeping;
- **yellow**: you may wake up and play quietly in bed;
- **green**: you may get up.

A white dot moves along the bar: half a bar means half the night. During the day the bar stays green and moves on towards bedtime, with the optional **nap** shown in its own colour.

| 🔴 Night | 🟡 Okay to wake | 🟢 Okay to get up |
|---|---|---|
| ![Night](docs/img/photo-nuit.jpg) | ![Okay to wake](docs/img/photo-reveil.jpg) | ![Okay to get up](docs/img/photo-lever.jpg) |

<sub>Staged scenes: AI-generated illustrations, fictional children, on purpose: no real child or home is shown. The exact behaviour is shown below by the simulator, which runs the real firmware.</sub>

| Night: red | Okay to wake: yellow | Okay to get up: green | Daytime, with a nap |
|---|---|---|---|
| ![Night](docs/img/facade-nuit.png) | ![Yellow](docs/img/facade-jaune.png) | ![Green](docs/img/facade-vert.png) | ![Day with nap](docs/img/facade-sieste.png) |

The clock also shows the time and the day of the week, adapts its brightness to the room, and lights up for a few seconds on a **double tap**.

- **[Online simulator](https://airwaner.github.io/WakeBar-Clock/simulateur/)**: the real firmware, compiled to WebAssembly, running in your browser.
- **[Browser flasher](https://airwaner.github.io/WakeBar-Clock/flasheur/)**: program a board over USB-C from Chrome or Edge, nothing to install.
- Settings from any phone on the home Wi-Fi: no app, no account, no cloud.
- Optional **Home Assistant** integration over MQTT (auto-discovery): room light level, dark / lit, current phase; and commands: sleep-in tomorrow, school day or not tomorrow, nap today.

![The PCB, front side](docs/img/T10-face-avant.png)

## Repository

![Assembly: the board slides into the case, the right cap clips on, no screws](docs/img/montage-boitier.gif)

| Folder | Content |
|---|---|
| `carte/` | PCB (KiCad 10) and JLCPCB-ready production files (Gerber, BOM, placement). |
| `boitier/` | Enclosure: print-ready Bambu Studio file, assembled model, Fusion 360 source. |
| `firmware/` | ESP32-C3 firmware (PlatformIO, Arduino). |
| `simulateur/` | Simulator: the firmware core on a PC or in the browser. |
| `docs/` | User guides and technical documentation. |
| `site/` | Project website (simulator and flasher). |

Documentation is written in French.

## Say thanks

WakeBar Clock is free and will stay free. If it saved you a few lie-ins, you can [buy its author a coffee on Ko-fi](https://ko-fi.com/airwaner) ☕

## Licences

- Software: **GPL v3** (`LICENSE`).
- Hardware (PCB and enclosure): **CERN-OHL-S v2** (`carte/LICENCE`).

Provided as is, without warranty.
