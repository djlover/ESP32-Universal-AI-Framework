# OTA signing and deployment
Use ESP-IDF signed-app verification without hardware secure boot for the first development profile; no irreversible eFuse changes. The signing key must be generated once outside the public repository, backed up securely, and stored as a GitHub Actions secret by the owner (never paste it into a chat or commit it). Each hardware profile must use the corresponding ESP-IDF signing scheme. The same trusted key is required for subsequent applications. Signed update verification is mandatory; unsigned CI builds must never deploy to devices.

The OTA manager rejects non-HTTPS URLs, disables redirects, checks project name and rejects the same version. It is not yet invoked: a signed manifest with monotonic release sequence, hardware/profile binding, time synchronization, explicit channel selection and health tests must be integrated first. Direct GitHub Pages URLs are preferable for this implementation because GitHub Releases download URLs redirect. The signed app must keep OTA functionality. Two-slot profiles have no independent permanent recovery loader.

Reference: https://docs.espressif.com/projects/esp-idf/en/release-v5.4/esp32/api-reference/kconfig.html
