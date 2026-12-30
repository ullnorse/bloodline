-- U-Boot autoboot interrupt + XMODEM-CRC image transfer
-- Run with: bloodline --sim uboot --script examples/uboot_xmodem_flash.lua

log("Interrupting U-Boot autoboot...")
send("\r")
local ok1, prompt = expect("U-Boot>", 1500)
assert(ok1, "failed to reach U-Boot prompt")
log("Reached prompt: " .. prompt)

send_line("loadx 0x42000000")
local payload = "BLOODLINE_FIRMWARE_IMAGE_EXAMPLE_PAYLOAD_0123456789ABCDEF"
local xok, report = xmodem_send(payload, false)
assert(xok, "XMODEM transfer failed: " .. report)
log("Transfer: " .. report)

local ok2, summary = expect("CRC32=", 1500)
assert(ok2, "missing target CRC verification summary")
log("Target: " .. summary)
