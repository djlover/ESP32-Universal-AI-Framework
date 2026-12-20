# ESP32 Universal AI Framework — development protocol

Use this repository as shared infrastructure for ESP32 projects. Keep application code separate from reusable components. Select a hardware profile (chip, board, flash, PSRAM, network transport) before building. Never assume one binary works on every chip. Pin toolchains and dependencies. Build and test on GitHub Actions before release. Development releases must not automatically reach stable devices.

Initial USB installation must include a compatible bootloader, partition table and app. Subsequent updates use authenticated HTTPS, signed firmware, target and size validation, inactive OTA slot, boot health checks and rollback. Preserve NVS and provide a physical recovery path where supported. Never embed credentials or private signing keys. No automatic updates for safety-critical hardware without explicit deployment policy. No remote arbitrary command execution. Telemetry must be authenticated and opt-in.

Check actual build, release and device telemetry before claiming success. Do not equate compilation with hardware testing. Record unsupported targets and failures. Do not change unrelated projects or deploy without the configured authorization. Each project must pin a framework version and unique project/device identity.
