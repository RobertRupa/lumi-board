import hashlib
import os
import struct
import sys

import gdb


QSPI = 0xA0001000
CR = QSPI + 0x00
SR = QSPI + 0x08
FCR = QSPI + 0x0C
DLR = QSPI + 0x10
CCR = QSPI + 0x14
AR = QSPI + 0x18
DR = QSPI + 0x20
FLASH_SIZE = 256 * 1024
SECTOR_SIZE = 4096
PAGE_SIZE = 256

inferior = gdb.selected_inferior()


def read32(address):
    data = inferior.read_memory(address, 4).tobytes()
    return struct.unpack("<I", data)[0]


def write32(address, value):
    inferior.write_memory(address, struct.pack("<I", value & 0xFFFFFFFF))


def wait_until(predicate, description, tries=200000):
    for _ in range(tries):
        if predicate():
            return
    raise RuntimeError("timeout: " + description)


def qspi_abort():
    write32(CR, read32(CR) | 2)
    wait_until(lambda: (read32(SR) & (1 << 5)) == 0, "abort")
    write32(CR, read32(CR) & ~2)
    write32(FCR, 0x1F)


def command_only(instruction):
    write32(FCR, 0x1F)
    write32(CCR, (1 << 8) | instruction)
    wait_until(lambda: (read32(SR) & (1 << 1)) != 0, "command complete")
    write32(FCR, 0x1F)


def status_register():
    qspi_abort()
    write32(DLR, 0)
    write32(CCR, (1 << 26) | (1 << 24) | (1 << 8) | 0x05)
    wait_until(lambda: (read32(SR) & (1 << 1)) != 0, "status read")
    value = read32(DR) & 0xFF
    write32(FCR, 0x1F)
    return value


def wait_flash_ready():
    wait_until(lambda: (status_register() & 1) == 0, "flash ready")


def read_indirect(address, size):
    print(" indirect read %08x + %d" % (address, size), flush=True)
    qspi_abort()
    data = bytearray()
    write32(DLR, size - 1)
    write32(AR, address)
    # Same quad-read encoding as the stock memory-mapped command, except
    # FMODE is switched from memory-mapped (3) to indirect read (1).
    write32(CCR, 0x1710EDEB)
    while len(data) < size:
        if len(data) == 0:
            print(" waiting for QSPI FIFO", flush=True)
        wait_until(
            lambda: ((read32(SR) >> 8) & 0x3F) != 0,
            "read fifo")
        data.extend(struct.pack("<I", read32(DR)))
    wait_until(lambda: (read32(SR) & (1 << 1)) != 0, "read complete")
    write32(FCR, 0x1F)
    print(" indirect read complete", flush=True)
    return bytes(data[:size])


def write_enable():
    qspi_abort()
    command_only(0x06)
    wait_until(lambda: (status_register() & 2) != 0, "write enable")


def erase_sector(address):
    write_enable()
    write32(FCR, 0x1F)
    write32(AR, address)
    write32(CCR, (2 << 12) | (1 << 10) | (1 << 8) | 0x20)
    wait_until(lambda: (read32(SR) & (1 << 1)) != 0, "sector erase")
    write32(FCR, 0x1F)
    wait_flash_ready()


def program_page(address, data):
    write_enable()
    write32(FCR, 0x1F)
    write32(DLR, len(data) - 1)
    write32(AR, address)
    write32(CCR, (1 << 24) | (2 << 12) | (1 << 10) | (1 << 8) | 0x02)
    for offset in range(0, len(data), 4):
        wait_until(
            lambda: ((read32(SR) >> 8) & 0x3F) < 28,
            "write fifo")
        write32(DR, struct.unpack("<I", data[offset:offset + 4])[0])
    wait_until(lambda: (read32(SR) & (1 << 1)) != 0, "page program")
    write32(FCR, 0x1F)
    wait_flash_ready()


def read_jedec():
    qspi_abort()
    write32(DLR, 2)
    write32(CCR, (1 << 26) | (1 << 24) | (1 << 8) | 0x9F)
    wait_until(lambda: (read32(SR) & (1 << 1)) != 0, "JEDEC read")
    raw = read32(DR)
    return bytes((raw & 0xFF, (raw >> 8) & 0xFF, (raw >> 16) & 0xFF))

def read_sfdp():
    qspi_abort()
    write32(DLR, 255)
    write32(AR, 0)
    write32(CCR, (1 << 26) | (1 << 24) | (8 << 18) |
            (2 << 12) | (1 << 10) | (1 << 8) | 0x5A)
    data = bytearray()
    while len(data) < 256:
        wait_until(lambda: ((read32(SR) >> 8) & 0x3F) != 0, "SFDP fifo")
        data.extend(struct.pack("<I", read32(DR)))
    wait_until(lambda: (read32(SR) & (1 << 1)) != 0, "SFDP read")
    write32(FCR, 0x1F)
    return bytes(data)


def main():
    image_path = os.environ.get("FIRMWARE_IMAGE")
    if not image_path:
        raise RuntimeError("FIRMWARE_IMAGE is not set")
    image = open(image_path, "rb").read()
    if not image or len(image) > FLASH_SIZE:
        raise RuntimeError("firmware must be between 1 and 262144 bytes")
    expected = hashlib.sha256(image).hexdigest()
    print("QSPI JEDEC: " + read_jedec().hex(" "), flush=True)
    if os.environ.get("QSPI_PROBE_ONLY") == "1":
        print(" Reading mapped QSPI", flush=True)
        mapped = inferior.read_memory(0x90000000, 32).tobytes()
        print(" Reading indirect QSPI", flush=True)
        indirect = read_indirect(0, 32)
        print("Mapped QSPI:   " + mapped.hex(" "), flush=True)
        print("Indirect QSPI: " + indirect.hex(" "), flush=True)
        if mapped != indirect:
            raise RuntimeError("mapped/indirect read mismatch")
        return

    print("Erasing active QSPI slot (256 KiB)...")
    for address in range(0, FLASH_SIZE, SECTOR_SIZE):
        erase_sector(address)

    print("Programming %d bytes..." % len(image))
    for address in range(0, len(image), PAGE_SIZE):
        page = image[address:address + PAGE_SIZE]
        page += b"\xff" * (PAGE_SIZE - len(page))
        program_page(address, page)

    print("Verifying programmed image...")
    readback = read_indirect(0, ((len(image) + 3) // 4) * 4)
    actual = hashlib.sha256(readback[:len(image)]).hexdigest()
    if actual != expected:
        print("Expected: " + expected)
        print("Actual:   " + actual)
        raise RuntimeError("QSPI verify failed")
    print("QSPI verify OK: " + actual)


try:
    main()
except Exception as error:
    print("QSPI programming failed: " + str(error), file=sys.stderr)
    gdb.execute("set confirm off")
    raise
