[![CI](https://github.com/ullnorse/bloodline/actions/workflows/ci.yml/badge.svg)](https://github.com/ullnorse/bloodline/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![Blood](https://img.shields.io/badge/Blood-0.0.26-dc1f3a.svg)](https://github.com/anomalyco/blood)
[![Platform](https://img.shields.io/badge/platform-Linux%20%7C%20macOS-blue.svg)](#platform-support)

# BloodLine

A native serial terminal, binary protocol analyzer, live telemetry plotter, and Lua-scriptable hardware workbench written in [Blood](https://github.com/anomalyco/blood).

BloodLine compiles to a single self-contained native binary (~3.4 MB) with three interfaces: a full-screen terminal UI (`pkg/tui`), an offline embedded graphical Web Workbench (`pkg/http`), and a scriptable CLI for headless capture, Lua automation, and XMODEM transfers.

![BloodLine Web Workbench — Dark Theme](screenshots/web_dark.png)

## Why BloodLine

Embedded debugging usually splits across five separate tools: a serial monitor for text logs, a binary viewer for hex/CRCs, a plotter for sensor streams, a macro tool for bootloader prompts, and a separate transfer utility for XMODEM. BloodLine combines them into one binary built around Blood's typed effects (`service SerialBus`), sandboxed Lua 5.1 (`pkg/lua`), and built-in formal verification (`pkg/verify`).

It succeeds [`rustcom`](https://github.com/ullnorse/rustcom) and keeps full compatibility with its serial CLI flags (`-d`, `-b`, `-t`, `-p`, `-s`, `-f`).

## Features

- **Calm day-to-day workflow, deep workbench on demand**
  - Clean default console with inline port/baud controls, live filter, and auto-hiding oscilloscope and tab bar; press `Ctrl+B` (Web) or `F3` (TUI) to slide open the full `Tools` drawer (Profiles, Framing, Pins/LEDs, Macros, Triggers, Lua 5.1, XMODEM).
  - Listen-only (TX lock) mode for safely monitoring a live production bus.
- **Serial & network transports**
  - POSIX `termios` UART ports (`/dev/ttyACM*`, `/dev/ttyUSB*`, `/dev/ttyS*`, `/dev/pts/*`) with Linux `termios2`/`BOTHER` custom baud rates and macOS `IOSSIOSPEED`.
  - Raw TCP serial bridges (`tcp://host:port` for `ser2net`, ESP-Link, QEMU UART).
  - Linux sysfs USB port discovery (`VID:PID`, manufacturer/vendor resolution, product, serial number, driver) plus `/dev/serial/by-id` and `/dev/serial/by-path` identity tracking so auto-reconnect follows a board even if it re-enumerates to a new `/dev/ttyACM*` number.
  - Built-in virtual devices (`sim://esp32-telemetry`, `sim://uboot-xmodem`, `sim://cobs-sensor`, `sim://loopback`) for testing without physical hardware.
- **Multi-session workspace & protocol inspection**
  - Multi-tab sessions with background polling and unread counters.
  - Six live display radices: `TEXT` (ANSI SGR), `HEX`, `16-byte HEX DUMP`, `ESC` (`<CR><LF><NUL><STX>`), `BIN`, and `DEC`.
  - Click-to-inspect packet analyzer computing `XOR8`, `SUM8`, `CRC-8/Maxim`, `CRC-16/Modbus`, `CRC-16/XMODEM`, `CRC-32/IEEE`, and `u16`/`u32` (LE/BE) decodings.
  - Streaming wire framers for Line (`LF`/`CRLF`), Raw chunks, COBS (with Maxim CRC-8 verification), SLIP (RFC 1055), and custom sync-byte headers (e.g. `AA 55`).
- **TX composer, hardware pins & triggers**
  - Text, Hex, and mixed ASCII/hex/escape TX input (`0x02 "AT+VER\r\n" 0x03`) with optional auto-appended checksum/CRC (`+XOR8`, `+SUM8`, `+CRC8`, `+MOD16`, `+XMOD16`, `+CRC32`).
  - Live `DTR` / `RTS` toggles, one-click ESP32/MCU `DTR+RTS` reset pulse, UART `BREAK`, and live `CTS` / `DSR` / `DCD` / `RI` modem status LEDs.
  - Regex/substring trigger engine for automatic line highlighting, hit counters, and auto-responders (e.g. interrupting U-Boot autoboot).
  - Programmable quick-send macros, command history, and periodic auto-send.
- **Automation & bootloader transfers**
  - Sandboxed Lua 5.1 scripting (`pkg/lua`) with bounded execution steps and memory limits, runnable from the CLI (`--script`, `--eval`) or inside the Web Workbench.
  - Native **XMODEM-CRC (128B SOH)** and **XMODEM-1K (1024B STX)** sender with retry handling and CRC-32 verification.
- **Live telemetry plotting & capture**
  - Auto-parses `key:val`, `key=val`, Teleplot `>key:val`, flat JSON (`{"temp":24.3,"hum":58.1}`), CSV numbers, and decoded COBS IMU packets.
  - 60fps HTML5 Canvas oscilloscope (normalized or raw Y-axis, hover crosshairs, channel toggles) in the Web Workbench, plus Unicode Braille waveforms and sparklines in the native TUI.
  - Capture export to `.log`, `.csv`, and `.jsonl`, plus offline `.jsonl` session replay.

## Platform Support

| Platform | Status | Notes |
|---|---|---|
| Linux x86_64 | Tested | Full `termios` + `termios2` custom baud + sysfs USB `by-id` discovery + PTY & TCP tests |
| macOS arm64 | Supported (CI) | `termios` + `IOSSIOSPEED` custom baud + POSIX `poll`/`ioctl`; sysfs USB metadata is Linux-only |
| Windows | Not yet supported | POSIX `termios` C shim (`src/serial_sys.c`) targets Linux and macOS |

> **Toolchain note:** Blood (`anomalyco/blood`) is pre-alpha (`v0.0.26`). BloodLine pins its dependencies in `package.lock` and checks cleanly against `v0.0.26`.

## Installation

### Prerequisites

- [Blood toolchain `v0.0.26`](https://github.com/anomalyco/blood) (`curl -fsSL https://blood-lang.org/install.sh | sh`)
- Clang 16+ (Ubuntu/Debian: `sudo apt install clang`; macOS: Xcode Command Line Tools)
- [`just`](https://github.com/casey/just) (optional)

### Upgrade

Once installed, BloodLine can self-upgrade in-place from GitHub Releases (native HTTPS/TLS + SHA-256 verification + atomic replace):

```bash
bloodline --upgrade --check   # Check if a newer release is available
bloodline --upgrade           # Download, verify SHA-256, and replace binary atomically
```

### Build from source

```bash
git clone https://github.com/ullnorse/bloodline.git
cd bloodline
blood build bloodline.main -o ./bloodline
```

Optionally symlink `./bloodline` into `~/.local/bin/bloodline`:

```bash
ln -sf "$PWD/bloodline" ~/.local/bin/bloodline
```

On Linux, ensure your user has permission to access serial devices:

```bash
sudo usermod -aG dialout "$USER"
```

## Usage

### Native TUI (default)

```bash
# Connect to a physical UART device
bloodline -d /dev/ttyACM0 -b 115200

# Connect to a TCP serial bridge (ser2net / QEMU / ESP-Link)
bloodline -d tcp://127.0.0.1:4000

# Try the built-in virtual ESP32-C6 sensor lab (no hardware required)
bloodline --sim
```

### Graphical Web Workbench

Serves a self-contained offline UI on loopback (`127.0.0.1`) with zero external assets or runtime dependencies:

```bash
bloodline --web --port 8880
bloodline --web --sim --port 8880
```

### Headless CLI, Port Listing & XMODEM

```bash
# List physical USB/UART ports (VID:PID, driver, by-id) and virtual devices
bloodline --list

# Stream serial output with timestamps and save capture on exit
bloodline -d /dev/ttyACM0 -b 115200 --headless --timestamps --log session.jsonl

# Decode binary COBS frames in headless mode
bloodline --sim cobs --frame cobs --headless --max-lines 5

# Send a binary image via XMODEM-CRC (add --xmodem-1k for 1024B blocks)
bloodline -d /dev/ttyUSB0 -b 115200 --xmodem firmware.bin
```

### Lua 5.1 Automation

Run automation scripts from files ([`examples/`](examples/)) or inline via `--eval`:

```bash
bloodline --sim esp32 --script examples/esp32_selftest.lua
bloodline --sim uboot --script examples/uboot_xmodem_flash.lua
```

Available host functions inside Lua scripts:

| Function | Description |
|---|---|
| `drain()` | Flush stale unread RX bytes before sending a command |
| `send(bytes)` / `send_line(str)` | Write raw bytes or a line terminated with `\n` |
| `send_hex(hex_str)` / `send_mixed(expr)` | Write parsed hex or mixed ASCII/hex bytes |
| `expect(pattern, timeout_ms)` | Wait for regex/substring match; returns `(matched, line)` |
| `sleep(ms)` | Sleep up to 5000 ms |
| `set_dtr(bool)` / `set_rts(bool)` | Control modem lines |
| `reset()` / `send_break()` | Pulse `DTR+RTS` reset or send UART break |
| `xmodem_send(bytes, use_1k)` | Run XMODEM-CRC/1K transfer; returns `(ok, message)` |
| `crc8` / `crc16_modbus` / `crc16_xmodem` / `crc32` | Compute uppercase hex CRC strings |
| `log(msg)` | Emit a line to stdout and the session log |

### CLI Options

```text
MODES:
  --tui                               Full-screen native TUI (default)
  --web                               Offline Graphical Web Workbench
  --port <PORT>                       HTTP port for --web [default: 8880]
  --headless                          Scriptable CLI stream to stdout
  --script <FILE.lua>                 Run a Lua 5.1 automation script
  --eval <LUA>                        Run inline Lua 5.1 automation code
  --xmodem <FILE> [--xmodem-1k]       Send file via XMODEM-CRC / XMODEM-1K
  --list                              List discovered physical and virtual ports
  --upgrade [--check] [--force]       Self-upgrade binary from GitHub Releases (SHA-256 verified)
  --sim [esp32|uboot|loopback|cobs]   Connect to a built-in virtual device

SERIAL OPTIONS (compatible with rustcom):
  -d, --device <DEVICE>               Device path, tcp://host:port, or sim://...
  -b, --baudrate <BAUD>               Baud rate (standard or custom) [default: 115200]
  -t, --data-bits <5|6|7|8>           Data bits [default: 8]
  -p, --parity <none|odd|even>        Parity [default: none]
  -s, --stop-bits <1|2>               Stop bits [default: 1]
  -f, --flow-control <MODE>           none, software, hardware [default: none]

WORKBENCH OPTIONS:
  --connect                           Connect immediately on startup
  --hex | --hexdump | --escapes | --binary | --dec
  --line-end <none|lf|cr|crlf>        TX line ending [default: lf]
  --frame <line|raw|cobs|slip|sync>   Wire framing protocol [default: line]
  --filter <REGEX>                    Initial regex/substring filter
  --theme <dark|light>                UI theme [default: dark]
  --timestamps | --no-timestamps
  --auto-reconnect | --no-auto-reconnect
  --log <PATH>                        Export capture on exit (.log/.csv/.jsonl)
  --max-lines <N>                     Stop headless mode after N RX frames
  --config <PATH>                     TOML config file (default: ~/.config/bloodline/config.toml)
```

## Screenshots

### Web Workbench — Lua 5.1 Automation & U-Boot XMODEM-CRC Flash
![Lua 5.1 Automation & XMODEM-CRC](screenshots/web_lua_xmodem.png)

### Web Workbench — Light Theme, 16-Byte Hex Dump & Link Tools Drawer
![Light Theme, Hex Dump & Link Drawer](screenshots/web_light_hexdump.png)

### Native Blood TUI (`pkg/tui` + Braille Oscilloscope & Sparklines)
![Native Blood TUI](screenshots/tui_dark.png)

## Development & Verification

```bash
blood check --all-errors   # Type, ownership, and effect check
blood lint                 # Static linter (0 findings)
blood test                 # 32 tests (verify properties, FSM model check, PTY, TCP, TUI, HTTP, upgrade)
blood build bloodline.main -o ./bloodline
# or:
just ci
```

The test suite includes:
- **Property-based shrinking proofs (`pkg/verify`)** for Hex roundtrips, COBS & SLIP framing across arbitrary byte-chunk splits, XMODEM-CRC/1K block integrity and bit-flip rejection, and plotter ring-buffer statistics.
- **Exhaustive finite-state model checking (`verify.Model` + `sp.explore`)** covering every reachable state of the serial connection lifecycle.
- **Real OS integration tests** against a Linux kernel PTY pair (`termios`) and a loopback TCP listener, plus `MemFs` sysfs discovery, headless `tui.TestApp`, and zero-socket `http.Call.Loopback` tests.

See [`docs/architecture.md`](docs/architecture.md) for module layout and effect wiring details.

## License

MIT — see [LICENSE](LICENSE).
