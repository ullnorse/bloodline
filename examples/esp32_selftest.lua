-- ESP32-C6 automated bench check
-- Run with: bloodline --sim esp32 --script examples/esp32_selftest.lua

log("Querying device status...")
drain()
send_line("status")
local ok1, line1 = expect("ESP32", 1500)
assert(ok1, "timed out waiting for status response")
log("Status: " .. line1)

send_line("led on")
local ok2, line2 = expect("LED -> ON", 1500)
assert(ok2, "LED did not acknowledge")
log("GPIO: " .. line2)

send_line("ping")
local ok3, line3 = expect("PONG", 1500)
assert(ok3, "ping did not respond")
log("Ping: " .. line3)
log("PASS: all checks succeeded")
