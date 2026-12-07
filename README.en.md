# WakeBar Clock

**An open-source "okay-to-wake" clock and night light for children.** *([Version française](README.md))*

![WakeBar Clock at night](docs/img/facade-nuit.png)

Children who cannot read the time yet see **how far along their night is** on a light bar:

- **red**: night time, keep sleeping;
- **yellow**: you may wake up and play quietly in bed;
- **green**: you may get up.

A white dot moves along the bar: half a bar means half the night. During the day the bar stays green and moves on towards bedtime, with the optional **nap** shown in its own colour.

| Night: red | Okay to wake: yellow | Okay to get up: green | Daytime, with a nap |
|---|---|---|---|
| ![Night](docs/img/facade-nuit.png) | ![Yellow](docs/img/facade-jaune.png) | ![Green](docs/img/facade-vert.png) | ![Day with nap](docs/img/facade-sieste.png) |

The clock also shows the time and the day of the week, adapts its brightness to the room, and lights up for a few seconds on a **double tap**.

- **[Online simulator](https://airwaner.github.io/WakeBar-Clock/simulateur/)**: the real firmware, compiled to WebAssembly, running in your browser.
- **[Browser flasher](https://airwaner.github.io/WakeBar-Clock/flasheur/)**: program a board over USB-C from Chrome or Edge, nothing to install.
- Settings from any phone on the home Wi-Fi: no app, no account, no cloud.

![The PCB, front side](docs/img/T10-face-avant.png)

## Repository

| Folder | Content |
|---|---|
| `carte/` | PCB (KiCad 10) and JLCPCB-ready production files (Gerber, BOM, placement). |
| `boitier/` | Enclosure: print-ready Bambu Studio file, assembled model, Fusion 360 source. |
| `firmware/` | ESP32-C3 firmware (PlatformIO, Arduino). |
| `simulateur/` | Simulator: the firmware core on a PC or in the browser. |
| `docs/` | User guides and technical documentation. |
| `site/` | Project website (simulator and flasher). |

Documentation is written in French.

## Licences

- Software: **GPL v3** (`LICENSE`).
- Hardware (PCB and enclosure): **CERN-OHL-S v2** (`carte/LICENCE`).

Provided as is, without warranty.
