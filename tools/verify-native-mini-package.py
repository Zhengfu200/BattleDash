"""Verify the locally built native-mini Geode package against its source files."""
import hashlib
import json
from pathlib import Path
import zipfile

root = Path(__file__).resolve().parents[1]
package = root / "build/native-mini/battledash.multiplayer.geode"
with zipfile.ZipFile(package) as archive:
    manifest = json.loads(archive.read("mod.json"))
    assert manifest["version"] == "v0.25.1", manifest["version"]
    for script in ("relay", "arena-room", "arena-combat"):
        name = f"resources/battledash.multiplayer/{script}.mjs"
        assert archive.read(name) == (root / f"server/{script}.mjs").read_bytes(), name
    dll = "battledash.multiplayer.dll"
    assert archive.read(dll) == (root / "build/native-mini" / dll).read_bytes(), dll
    for name in manifest["resources"]["files"]:
        assert archive.read(f"resources/battledash.multiplayer/{Path(name).name}") == (root / name).read_bytes(), name
    print("Verified v0.25.1 manifest, Windows DLL and three relay scripts")
print(f"Package: {package}")
print(f"SHA-256: {hashlib.sha256(package.read_bytes()).hexdigest()}")
