"""Generate ESP Web Tools manifests from actual ESP-IDF flash offsets."""
import json
import pathlib
import shutil
import sys

target = sys.argv[1]
families = {"esp32": "ESP32", "esp32s2": "ESP32-S2", "esp32s3": "ESP32-S3", "esp32c3": "ESP32-C3", "esp32c6": "ESP32-C6"}
if target not in families:
    raise SystemExit("Unsupported web installer target")
build = pathlib.Path("build")
output = pathlib.Path("web-package") / target
output.mkdir(parents=True, exist_ok=True)
args = json.loads((build / "flasher_args.json").read_text())
parts = []
for offset, filename in args["flash_files"].items():
    source = build / filename
    name = source.name
    if (output / name).exists():
        raise ValueError("Duplicate binary basename")
    shutil.copyfile(source, output / name)
    parts.append({"path": name, "offset": int(offset, 0)})
manifest = {"name": "Universal AI — smoke test", "version": "0.0.1-dev", "new_install_prompt_erase": True, "builds": [{"chipFamily": families[target], "parts": sorted(parts, key=lambda x: x["offset"])}]}
(output / "manifest.json").write_text(json.dumps(manifest, indent=2))
