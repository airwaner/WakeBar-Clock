# WakeBar Clock

**An open-source "okay-to-wake" clock and night light for children.** *([Version française](README.md))*

Children who cannot read the time yet see **how far along their night is** on a light bar:

- **red**: night time, keep sleeping;
- **yellow**: you may wake up and play quietly in bed;
- **green**: you may get up.

A white dot moves along the bar: half a bar means half the night. During the day the bar stays green and moves on towards bedtime, with the optional **nap** shown in its own colour.

The clock also shows the time and the day of the week, adapts its brightness to the room, and lights up for a few seconds on a **double tap**.

- **[Online simulator](https://airwaner.github.io/WakeBar-Clock/simulateur/)**: the real firmware, compiled to WebAssembly, running in your browser.
- **[Browser flasher](https://airwaner.github.io/WakeBar-Clock/flasheur/)**: program a board over USB-C from Chrome or Edge, nothing to install.
- Settings from any phone on the home Wi-Fi: no app, no account, no cloud.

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
