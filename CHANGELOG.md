# Changelog

All notable changes to BloodLine will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [0.2.0] - 2026-12-30

### Added
- Native POSIX `termios` / Linux `termios2` custom-baud serial driver and raw TCP bridge (`tcp://host:port`) via `SerialSys` C11 FFI and `service SerialBus` typed effect layer.
- Linux sysfs USB serial discovery (`VID:PID`, manufacturer, product, serial number, driver) with `/dev/serial/by-id` and `/dev/serial/by-path` persistent topology reconnection across device re-enumeration.
- Three interfaces in one native binary: full-screen native TUI (`pkg/tui` + Unicode Braille plotter and sparklines), offline embedded Web Workbench (`pkg/http` + 60fps HTML5 Canvas oscilloscope), and scriptable headless CLI (`--headless`, `--list`, `--script`, `--eval`, `--xmodem`).
- Multi-session tabbed workspace with background polling and unread indicators.
- Six display radices (`TEXT`, `HEX`, `16-byte HEX DUMP`, `ESC`, `BIN`, `DEC`), click-to-inspect live packet & CRC analyzer (`XOR8`, `SUM8`, `CRC8-Maxim`, `CRC16-Modbus`, `CRC16-XMODEM`, `CRC32-IEEE`, `u16`/`u32` LE/BE), mixed ASCII/hex TX composer (`0x02 "AT" \r\n`), and automatic TX checksum append.
- Wire framing decoders for Line, Raw, COBS (with Maxim CRC-8), SLIP (RFC 1055), and custom sync-byte headers.
- Regex/substring trigger engine with line highlighting, hit counters, and automatic replies.
- Sandboxed Lua 5.1 automation host (`pkg/lua`) exposing `send`, `send_line`, `send_hex`, `send_mixed`, `expect`, `sleep`, `reset`, `set_dtr`, `set_rts`, `send_break`, `xmodem_send`, and CRC helpers.
- XMODEM-CRC (128B SOH) and XMODEM-1K (1024B STX) sender and virtual U-Boot receiver (`sim://uboot-xmodem`), plus `sim://esp32-telemetry`, `sim://loopback`, and `sim://cobs-sensor`.
- Saved TOML configuration, board profiles, capture export (`.log`, `.csv`, `.jsonl`), and offline `.jsonl` session replay.
- Verification suite (`pkg/verify` shrinking property tests, exhaustive finite-state model check, `MemFs` sysfs tests, real Linux PTY and loopback TCP integration tests, headless `tui.TestApp` test, and zero-socket `http.Call.Loopback` tests).
