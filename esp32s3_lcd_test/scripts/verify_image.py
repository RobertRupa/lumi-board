from pathlib import Path
import sys
target = sys.argv[1]
expected = {"n8r8": (2, 3), "n16r8": (2, 4), "n32r16": (3, 5)}
mode, size = expected[target]
d = Path("dist")
merged = (d / f"merged-flash-v0.6.5-{target}.bin").read_bytes()
for offset, name in [(0,"bootloader.bin"),(0x8000,"partitions.bin"),(0xe000,"boot_app0.bin"),(0x10000,"firmware.bin")]:
    data = (d / name).read_bytes()
    assert merged[offset:offset+len(data)] == data, name
for name in ("bootloader.bin", "firmware.bin"):
    data = (d / name).read_bytes()
    assert data[0] == 0xe9, name
    assert data[2] == mode, (name, data[2], mode)
    assert data[3] >> 4 == size, (name, data[3] >> 4, size)
assert len(merged) <= 8*1024*1024
print(f"{target}: merged segments and flash headers verified, {len(merged)} bytes")
