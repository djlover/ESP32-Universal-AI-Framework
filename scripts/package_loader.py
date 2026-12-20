"""Package a signed bootstrap for ESP Web Tools using IDF-generated offsets."""
import json
import pathlib
import shutil
import sys
build = pathlib.Path(sys.argv[1])
output = pathlib.Path(sys.argv[2])
output.mkdir(parents=True, exist_ok=True)
args = json.loads((build / "flasher_args.json").read_text())
parts = []
for offset, filename in args["flash_files"].items():
    source = build / filename
    name = source.name
    assert not (output / name).exists(), name
    assert source.stat().st_size > 0
    shutil.copyfile(source, output / name)
    parts.append({"path": name, "offset": int(offset, 0)})
assert any(p["offset"] == 0x10000 and p["path"] == "univ_nanoc6_dev.bin" for p in parts)
assert any(p["offset"] == 0xe000 for p in parts)
manifest = {"name":"NanoC6 Universal Loader (dev)","version":"1","setupMode":"open-captive-v1","new_install_prompt_erase":True,
            "builds":[{"chipFamily":"ESP32-C6","parts":sorted(parts,key=lambda p:p["offset"])}]}
(output / "manifest.json").write_text(json.dumps(manifest,indent=2))
