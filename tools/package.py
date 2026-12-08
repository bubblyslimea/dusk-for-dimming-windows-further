"""pack the Windows download from the verified build and two text files"""
from pathlib import Path
from runpy import run_path
from hashlib import sha256
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED
import re

root = Path(__file__).resolve().parent.parent
out = root / "out"
exe = out / "Dusk.exe"
run_path(str(root / "source/tests/check_image.py"))["verify"](exe)
rc = (root / "source/Dusk.rc").read_text(encoding="utf-8")
version = re.search(r'"ProductVersion", "([0-9.]+)\\0"', rc).group(1)
image = exe.read_bytes()
def require(condition, message):
    if not condition:
        raise ValueError(message)

for label in (f"Dusk {version}", "Riri Fujiwara", "by Nelson Pires", "copy mushyslimea",
              "https://github.com/bubblyslimea", "https://ko-fi.com/ririfuji",
              "https://github.com/bubblyslimea/dusk-for-dimming-windows-further",
              "give riri a cookie on Ko-fi",
              "https://www.nelsonpires.com/software/dimmer"):
    require(label.encode("utf-16le") in image, "build and credits disagree")
for name in ("dxva2.dll", "SetMonitorBrightness", "GetMonitorBrightness", "GetPhysicalMonitorsFromHMONITOR"):
    for encoding in ("ascii","utf-16le"):
        require(name.lower().encode(encoding) not in image.lower(), "unexpected physical monitor controls")
require((root / "source/Dusk.manifest").read_bytes() in image, "unexpected app manifest")
def windows_text(path):
    return b"\xef\xbb\xbf" + path.read_text(encoding="utf-8-sig").replace("\n", "\r\n").encode("utf-8")

files = {"Dusk.exe": image, "START-HERE.txt": windows_text(root / "docs/START-HERE.txt"),
         "THIRD-PARTY-NOTICES.txt": windows_text(root / "THIRD-PARTY-NOTICES.txt")}
require(f"Dusk {version}".encode() in files["START-HERE.txt"], "check the version in the quick guide")
dest = out / f"Dusk-{version}-Windows-x64.zip"
with ZipFile(dest, "w", ZIP_DEFLATED, compresslevel=9) as archive:
    for name, data in files.items():
        # No builder timestamps or host file attributes in the download.
        entry = ZipInfo(name)
        entry.create_system = 0
        entry.external_attr = 0x20
        archive.writestr(entry, data, compress_type=ZIP_DEFLATED, compresslevel=9)
with ZipFile(dest) as archive:
    require(archive.testzip() is None and archive.namelist() == list(files), "check the ZIP contents")
    require(all(archive.read(n) == data for n, data in files.items()), "check the packaged files")
print(dest.name)
print("SHA-256", sha256(dest.read_bytes()).hexdigest())
