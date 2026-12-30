# BloodLine Architecture

BloodLine is structured around Blood's typed effect system (`service` / `layer` / `provide`) so the exact same session engine, protocol framers, Lua host, TUI, and HTTP workbench run identically over real OS hardware, raw TCP sockets, virtual simulators, and deterministic in-memory test layers.

## Effect Boundaries

```text
                ┌──────────────────┐  ┌──────────────────┐  ┌──────────────────┐
                │  Native TUI      │  │  Web Workbench   │  │  CLI / Headless  │
                │  (src/tui_app)   │  │  (src/web_*)     │  │  (src/headless)  │
                └────────┬─────────┘  └────────┬─────────┘  └────────┬─────────┘
                         └─────────────────────┼─────────────────────┘
                                               ▼
                             ┌───────────────────────────────────┐
                             │  Workspace & Session State Machine│
                             │  (src/workspace, src/session)     │
                             │  Framer · Plotter · Triggers · Lua│
                             └─────────────────┬─────────────────┘
                                               │ needs { SerialBus, Clock }
                                               ▼
                             ┌───────────────────────────────────┐
                             │        service SerialBus          │
                             └────────┬─────────────────┬────────┘
                                      │                 │
                       provide { SerialBus.Live }   provide { SerialBus.Sim }
                                      │                 │
                    ┌─────────────────┴──────────┐      └────────► Virtual Lab
                    ▼                            ▼                 (src/sim.blood)
          POSIX termios / ioctl           Raw TCP sockets
          (src/serial_ffi + .c)           (tcp://host:port)
```

### Services & Layers

- **`service SerialBus`** (`src/bus.blood`): Unified port discovery, open/close, timed non-blocking read/write, flush, `DTR`/`RTS`, modem line status, and UART break.
  - `SerialBus.Live`: Routes `sim://...` to the built-in virtual hardware table, `tcp://host:port` to non-blocking `TCP_NODELAY` sockets, and `/dev/*` paths to POSIX `termios`/`ioctl`.
  - `SerialBus.Sim`: Zero-FFI virtual device layer used by deterministic tests.
- **`extern service SerialSys`** (`src/serial_ffi.blood`, `src/serial_sys.c`): Minimal C11 shim wrapping `open`, `tcgetattr`/`tcsetattr`, Linux `TCGETS2`/`TCSETS2` (`BOTHER`) custom baud rates, macOS `IOSSIOSPEED`, `TIOCMGET`/`TIOCMBIS`/`TIOCMBIC`, `tcsendbreak`, `poll`, `getaddrinfo`/`connect`, and test-only `posix_openpt` / loopback TCP helpers.
- **`layer BloodLineLuaHost: lua.Host`** (`src/script.blood`): Bridges `pkg/lua` (pure-Blood sandboxed Lua 5.1) directly to `SerialBus` and `Clock` with bounded step/table/memory limits.
- **`service WebSessionStore` + `layer BloodLineWebApp: http.App`** (`src/web_server.blood`): Mutex-guarded multi-tab `Workspace` exposed via REST JSON endpoints and tested with zero-socket `http.Call.Loopback`.

## Module Map

| File | Responsibility |
|---|---|
| `src/serial_sys.c` | C11 POSIX `termios`/`termios2`/`ioctl`/`poll` + TCP socket + PTY test helper |
| `src/serial_ffi.blood` | `extern service SerialSys` bindings and typed `SerialError` mapping |
| `src/types.blood` | Core serial parameters, radices, framing modes, triggers, profiles, and JSON types |
| `src/ports.blood` | `/dev` + `/sys/class/tty` USB metadata + `/dev/serial/by-id` topology resolver |
| `src/sim.blood` | Virtual `esp32-telemetry`, `uboot-xmodem`, `cobs-sensor`, and `loopback` devices |
| `src/bus.blood` | `service SerialBus` effect with `Live` and `Sim` layers |
| `src/hex.blood` | Hex, HexDump, Binary, Decimal, Escapes, Mixed TX parser, CRCs, and packet inspector |
| `src/framing.blood` | Streaming Line, Raw, COBS, SLIP, and Sync-byte wire framers + Maxim CRC-8 |
| `src/xmodem.blood` | XMODEM-CRC (128B SOH) and XMODEM-1K (1024B STX) framing and transfer engine |
| `src/plotter.blood` | Telemetry auto-parser (`key:val`, `key=val`, `>key:val`, JSON, CSV), ring buffers, sparklines, and Unicode Braille plot renderer |
| `src/filter.blood` | `pkg/regex` filter with substring fallback and `pkg/ansi` sequence stripping |
| `src/triggers.blood` | Regex/substring trigger evaluation, highlight tags, hit counts, and auto-replies |
| `src/script.blood` | Sandboxed Lua 5.1 automation runtime (`BloodLineLuaHost`) and built-in presets |
| `src/config.blood` | `pkg/toml` configuration loader and atomic saver |
| `src/session.blood` | Core serial session state machine, jitter/rate estimators, DTR/RTS reset, and export/replay |
| `src/workspace.blood` | Multi-tab session manager with background polling |
| `src/tui_app.blood` | Full-screen `pkg/tui` application |
| `src/web_server.blood` | `pkg/http` router and JSON API |
| `src/web_ui.blood` | Embedded single-file HTML/CSS/Canvas Web Workbench |
| `src/cli.blood` | CLI parser (`rustcom`-compatible flags + BloodLine modes) |
| `src/headless.blood` | `--list`, `--headless`, `--script`/`--eval`, and `--xmodem` CLI runners |
| `src/main.blood` | Root capability wiring (`provide { std.sys.Host, ... }`) |

## Verification Strategy

1. **Property tests (`pkg/verify`)**: Randomized inputs with automatic shrinking validate Hex encode/parse roundtrips, COBS zero-free encoding & arbitrary chunk-split streaming, SLIP arbitrary chunk-split streaming, XMODEM-CRC/1K block integrity & single-bit flip rejection, and plotter ring-buffer bounds.
2. **Model checking (`verify.Model`)**: Exhaustively explores the finite-state model of the serial session (`Connect`, `Disconnect`, `Send`, `ToggleDtr`, `ToggleRts`, `TogglePause`, `ClearLog`) to prove invariant preservation in every reachable state.
3. **Simulated host tests**: `std.sys.MemFs` validates Linux sysfs USB discovery and TOML config persistence; `tui.TestApp` validates TUI rendering and interaction; `http.Call.Loopback` validates every Web API route without opening a socket.
4. **Real kernel integration tests**: Opens a real Linux PTY pair (`termios`) and a real loopback TCP listener to verify end-to-end C FFI behavior.
