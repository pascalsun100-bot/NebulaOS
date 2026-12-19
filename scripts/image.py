"""NebulaOS El Torito ISO9660 镜像打包脚本（零第三方依赖实现）。

功能：
1. 校验 build/boot.bin (2048 字节且包含 0x55AA 引导签名) 与 build/kernel.bin。
2. 校验内核大小不超过 Bootloader 读取上限 (64 个光盘扇区 = 131072 字节)。
3. 生成标准 ISO9660 + El Torito (No Emulation) 可引导镜像 NebulaOS.iso，
   并按照 El Torito Boot Info Table 规范回填 PVD LBA、文件 LBA、总长度和校验和。
"""
import struct
from pathlib import Path

SECTOR = 2048
KERNEL_SECTORS = 64  # 与 boot/boot.S 中 4 x 16 = 64 扇区读取逻辑严格保持一致


def _pad(data: bytes, size: int) -> bytes:
    if len(data) >= size:
        return data[:size]
    return data + b"\x00" * (size - len(data))


def _dir_record(name: bytes, lba: int, length: int, is_dir: bool) -> bytes:
    flags = 0x02 if is_dir else 0x00
    rec_len = 33 + len(name)
    if rec_len % 2 != 0:
        rec_len += 1
    rec = bytearray(rec_len)
    rec[0] = rec_len
    rec[1] = 0
    struct.pack_into("<I", rec, 2, lba)
    struct.pack_into(">I", rec, 6, lba)
    struct.pack_into("<I", rec, 10, length)
    struct.pack_into(">I", rec, 14, length)
    # 录制日期时间 (2026-12-19 12:00:00)
    rec[18:25] = bytes([126, 12, 19, 12, 0, 0, 32])
    rec[25] = flags
    rec[26] = 0
    rec[27] = 0
    struct.pack_into("<H", rec, 28, 1)
    struct.pack_into(">H", rec, 30, 1)
    rec[32] = len(name)
    rec[33:33 + len(name)] = name
    return bytes(rec)


def build_iso(boot_path: Path, kernel_path: Path, out_path: Path) -> None:
    boot = boot_path.read_bytes()
    kernel = kernel_path.read_bytes()

    if len(boot) != SECTOR or boot[510:512] != b"\x55\xaa":
        raise ValueError(f"Invalid boot.bin: len={len(boot)}, sig={boot[510:512].hex()}")
    max_kernel = KERNEL_SECTORS * SECTOR
    if not (0 < len(kernel) <= max_kernel):
        raise ValueError(f"Kernel size {len(kernel)} exceeds limit {max_kernel} bytes")

    payload_raw = bytearray(boot + kernel.ljust(max_kernel, b"\x00"))
    payload_sectors = len(payload_raw) // SECTOR

    # 扇区布局规划:
    # 0..15  : ISO9660 系统保留区
    # 16     : Primary Volume Descriptor (PVD)
    # 17     : El Torito Boot Record Volume Descriptor
    # 18     : Volume Descriptor Set Terminator
    # 19     : L Path Table
    # 20     : M Path Table
    # 21     : Root Directory
    # 22     : El Torito Boot Catalog
    # 23..   : NEBULA.BIN (Bootloader + Kernel)
    pvd_lba = 16
    pt_l_lba = 19
    pt_m_lba = 20
    root_lba = 21
    cat_lba = 22
    file_lba = 23
    total_sectors = file_lba + payload_sectors

    # 1. 回填 El Torito Boot Info Table (offset 8..24)
    struct.pack_into("<III", payload_raw, 8, pvd_lba, file_lba, len(payload_raw))
    csum = 0
    for off in range(64, len(payload_raw), 4):
        word = struct.unpack_from("<I", payload_raw, off)[0]
        csum = (csum + word) & 0xFFFFFFFF
    struct.pack_into("<I", payload_raw, 20, csum)

    # 2. Primary Volume Descriptor (扇区 16)
    pvd = bytearray(SECTOR)
    pvd[0] = 1
    pvd[1:6] = b"CD001"
    pvd[6] = 1
    pvd[8:40] = b"X86".ljust(32, b" ")
    pvd[40:72] = b"NEBULA_OS".ljust(32, b" ")
    struct.pack_into("<I", pvd, 80, total_sectors)
    struct.pack_into(">I", pvd, 84, total_sectors)
    struct.pack_into("<H", pvd, 120, 1)
    struct.pack_into(">H", pvd, 122, 1)
    struct.pack_into("<H", pvd, 124, 1)
    struct.pack_into(">H", pvd, 126, 1)
    struct.pack_into("<H", pvd, 128, SECTOR)
    struct.pack_into(">H", pvd, 130, SECTOR)
    struct.pack_into("<I", pvd, 132, 10)
    struct.pack_into(">I", pvd, 136, 10)
    struct.pack_into("<I", pvd, 140, pt_l_lba)
    struct.pack_into(">I", pvd, 148, pt_m_lba)
    root_ent = _dir_record(b"\x00", root_lba, SECTOR, True)
    pvd[156:156 + len(root_ent)] = root_ent
    pvd[881] = 1

    # 3. Boot Record Volume Descriptor (扇区 17)
    br = bytearray(SECTOR)
    br[0] = 0
    br[1:6] = b"CD001"
    br[6] = 1
    br[7:39] = b"EL TORITO SPECIFICATION".ljust(32, b"\x00")
    struct.pack_into("<I", br, 0x47, cat_lba)

    # 4. Volume Descriptor Set Terminator (扇区 18)
    term = bytearray(SECTOR)
    term[0] = 255
    term[1:6] = b"CD001"
    term[6] = 1

    # 5. Path Tables (扇区 19, 20)
    pt_l = _pad(struct.pack("<BBIBH", 1, 0, root_lba, 1, 0)[:8] + b"\x00\x00", SECTOR)
    # 修正标准 10 字节 Path Table Entry: len=1, ext=0, lba(4), parent=1(2), name=0, pad=0
    pt_l = _pad(struct.pack("<BBIHH", 1, 0, root_lba, 1, 0), SECTOR)
    pt_m = _pad(struct.pack(">BBIHH", 1, 0, root_lba, 1, 0), SECTOR)

    # 6. Root Directory (扇区 21)
    root_dir = bytearray(SECTOR)
    pos = 0
    for rec in (
        _dir_record(b"\x00", root_lba, SECTOR, True),
        _dir_record(b"\x01", root_lba, SECTOR, True),
        _dir_record(b"NEBULA.BIN;1", file_lba, len(payload_raw), False),
    ):
        root_dir[pos:pos + len(rec)] = rec
        pos += len(rec)

    # 7. El Torito Boot Catalog (扇区 22)
    cat = bytearray(SECTOR)
    # Validation Entry (32 bytes): header=1, platform=0, reserved=0, csum, 0x55 0xAA
    cat[0] = 1
    cat[1] = 0
    cat[30] = 0x55
    cat[31] = 0xAA
    wsum = sum(struct.unpack_from("<16H", cat, 0)) & 0xFFFF
    struct.pack_into("<H", cat, 28, (-wsum) & 0xFFFF)
    # Initial/Default Entry (32 bytes): bootable=0x88, no-emu=0, load_seg=0, sys=0, sec=4, rba=file_lba
    cat[32] = 0x88
    cat[33] = 0x00
    struct.pack_into("<H", cat, 38, 4)
    struct.pack_into("<I", cat, 40, file_lba)

    with out_path.open("wb") as f:
        f.write(b"\x00" * (16 * SECTOR))
        f.write(pvd)
        f.write(br)
        f.write(term)
        f.write(pt_l)
        f.write(pt_m)
        f.write(root_dir)
        f.write(cat)
        f.write(payload_raw)

    used_sectors = (len(kernel) + SECTOR - 1) // SECTOR
    print(f"Kernel: {len(kernel)} bytes ({used_sectors}/{KERNEL_SECTORS} sectors). Built {out_path}")


if __name__ == "__main__":
    build_iso(Path("build/boot.bin"), Path("build/kernel.bin"), Path("NebulaOS.iso"))
