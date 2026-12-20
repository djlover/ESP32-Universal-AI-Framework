# NanoC6 signed OTA development profile

The signed CI workflow generates a temporary RSA-3072 key if no persistent signing secret is configured. It builds version 1 (USB bootstrap) and a higher version (OTA candidate), verifies both signatures, and checks rejection of a modified image and a wrong key. Temporary-key artifacts are NOT deployed, because future versions would not be trusted by an installed device.

For persistent development releases, the repository owner must create the Actions secret UNIV_C6_SIGNING_KEY with an RSA-3072 private PEM generated locally. Keep a secure offline backup. Do not send the key in chat, commit it, or print it in logs. The corresponding public key is published and checked against the previous release before replacement. The secret authorizes signed development firmware on this specific project/profile/channel; restrict repository writers and workflow permissions accordingly.

From a trusted local shell with OpenSSL:
    openssl genrsa -out nanoc6-dev-signing-key.pem 3072

Configure the secret: https://github.com/djlover/ESP32-Universal-AI-Framework/settings/secrets/actions/new

Run the Signed NanoC6 OTA test workflow on main (or push an authorized loader change). On success, the publish job creates/updates the prerelease nanoc6-dev and its firmware.bin, bootstrap.zip, checksums and version. GitHub Pages builds the installer from that release, not ephemeral artifacts.

Native ESP-IDF verifies app signatures during OTA. Hardware Secure Boot and flash encryption are deliberately disabled for this bench profile; no eFuse changes are required. TLS uses the certificate bundle and SNTP. The release identity is univ_nanoc6_dev, bound in the signed app descriptor. The version is a monotonically increasing numeric build sequence. The device saves the highest attempted version in NVS and will not automatically retry a rejected/rolled-back version. Signed builds poll only the fixed NanoC6 development release URL. Unsigned builds cannot update. Never deploy this development profile to production/safety-critical equipment.

The first hardware test requires a backed-up or disposable NanoC6, Chrome/Edge desktop and physical USB access. The 4 MB profile has two 0x1e0000 OTA slots, no permanent factory recovery partition. The initial app occupies OTA_0; later updates alternate slots. The health check currently validates Wi-Fi availability for 15 seconds, not arbitrary application behavior. The local browser setup uses a temporary WPA2 AP and token; Wi-Fi credentials remain in NVS, which is not encrypted in this bench profile.

Other ESP32 families require their own signing and hardware profiles; only the generic unsigned loader builds are configured across five families so far.

Reference: https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32c6/api-reference/kconfig.html
