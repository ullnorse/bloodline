# Show available commands
default:
    @just --list

# Incremental type and ownership check
check:
    blood check --all-errors

# Static linter
lint:
    blood lint

# Run all unit, property, model-check, TUI, HTTP, PTY, and TCP tests
test:
    blood test

# Build native release binary
build:
    blood build bloodline.main -o ./bloodline

# Run full CI verification gate
ci: check lint test build
    @echo "All CI checks passed"

# Launch native TUI connected to virtual ESP32-C6 telemetry simulator
sim: build
    ./bloodline --sim

# Launch graphical Web Workbench on http://127.0.0.1:8880
web PORT="8880": build
    ./bloodline --web --sim --port {{PORT}}

# List physical USB/UART devices and virtual simulators
list: build
    ./bloodline --list

# Remove compiled binary
clean:
    rm -f ./bloodline
