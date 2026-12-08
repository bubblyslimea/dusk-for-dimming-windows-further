"""Check Dusk's x64 Windows binary before packaging. Python 3, no dependencies."""
import struct
import sys
from pathlib import Path

def verify(path):
    b = Path(path).read_bytes()
    def require(value, reason):
        if not value:
            raise ValueError(reason)
    def at(fmt, off):
        return struct.unpack_from("<" + fmt, b, off)
    require(b[:2] == b"MZ", "Missing DOS signature")
    pe, = at("I", 0x3c)
    require(b[pe:pe + 4] == b"PE\x00\x00", "Missing PE signature")
    machine, count = at("HH", pe + 4)
    header_size, flags = at("HH", pe + 20)
    opt = pe + 24
    require(machine == 0x8664 and at("H", opt)[0] == 0x20b, "Expected AMD64 PE32+")
    require(flags & 2 and not flags & 0x2000, "Expected an executable")
    require(at("H", opt + 68)[0] == 2, "Expected Windows GUI subsystem")
    require(at("H", opt + 70)[0] & 0x160 == 0x160, "Missing ASLR, high entropy or NX flag")
    require(header_size >= 240 and at("I", opt + 108)[0] >= 16, "Truncated data directory")
    ver = at("HH", opt + 48)
    load_rva, load_size = at("II", opt + 112 + 10 * 8)
    # MinGW-w64 on the release builder does not emit a GS load configuration.
    # Subsystem 6.3+ with an empty directory causes Windows error 0xc000007b.
    if ver >= (6, 3) and not (load_rva and load_size):
        raise ValueError("Windows startup regression: subsystem %d.%d with no load configuration (0xc000007b)" % ver)
    require(ver == (6, 2), "Unexpected release subsystem version %d.%d" % ver)
    entry, = at("I", opt + 16)
    entry_found = False
    for i in range(count):
        off = opt + header_size + i * 40
        virtual_size, rva, raw_size, start = at("IIII", off + 8)
        section_flags, = at("I", off + 36)
        require(start + raw_size <= len(b), "Section exceeds file size")
        if rva <= entry < rva + min(virtual_size, raw_size) and section_flags & 0x20000000:
            entry_found = True
    require(entry_found, "Entry point outside executable section")
    # Validate the image checksum with its own field excluded.
    expected, = at("I", opt + 64)
    data = bytearray(b)
    data[opt + 64:opt + 68] = bytes(4)
    if len(data) & 1:
        data.append(0)
    total = sum(x[0] for x in struct.iter_unpack("<H", data))
    while total >> 16:
        total = (total & 0xffff) + (total >> 16)
    require(total + len(b) == expected, "Invalid PE checksum")
    print("PASS: AMD64 GUI, subsystem 6.2, executable entry point, section bounds, ASLR/NX and checksum.")

if __name__ == "__main__":
    try:
        verify(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[2] / "out" / "Dusk.exe")
    except (OSError, ValueError, struct.error) as exc:
        sys.exit("FAIL: " + str(exc))
