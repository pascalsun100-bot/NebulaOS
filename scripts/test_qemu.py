"""NebulaOS QEMU 自动化冷启动、键盘输入与 VGA 显存/截图验证脚本。

通过 QEMU HMP monitor (`-monitor stdio`)：
1. 发送真实 PS/2 按键 (`sendkey`) 测试所有核心交互与边界用例；
2. 通过 `pmemsave 0xb8000 4000` 读取真实 VGA 文本显存并解析为 80x25 文本进行断言；
3. 通过 `screendump` 保存关键界面的 PPM 截图用于验收检查。
"""
import subprocess
import sys
import threading
import time
from pathlib import Path

QEMU_CANDIDATES = [
    r"D:\CODE\Environment\c\msys2\ucrt64\bin\qemu-system-i386.exe",
    "qemu-system-i386.exe",
    "qemu-system-x86_64.exe",
]

KEY_MAP = {
    " ": "spc", "\n": "ret", "\t": "tab", "-": "minus", "=": "equal",
    ".": "dot", ",": "comma", "/": "slash", ";": "semicolon", "'": "apostrophe",
    "[": "bracket_left", "]": "bracket_right", "\\": "backslash",
    "+": "shift-equal", "*": "shift-8", "(": "shift-9", ")": "shift-0",
    "!": "shift-1", "?": "shift-slash", ":": "shift-semicolon", "_": "shift-minus",
}


def find_qemu() -> str:
    for c in QEMU_CANDIDATES:
        p = Path(c)
        if p.exists():
            return str(p)
    return "qemu-system-i386"


class QemuSession:
    def __init__(self, iso_path: str, out_dir: Path):
        self.out_dir = out_dir
        self.out_dir.mkdir(parents=True, exist_ok=True)
        qemu = find_qemu()
        cmd = [
            qemu, "-m", "64", "-boot", "d", "-cdrom", iso_path,
            "-nic", "none", "-rtc", "base=localtime",
            "-display", "none", "-monitor", "stdio",
        ]
        self.proc = subprocess.Popen(
            cmd,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
        )
        # 后台持续排空 QEMU monitor stdout，避免管道写满阻塞
        self._drain_thread = threading.Thread(target=self._drain_stdout, daemon=True)
        self._drain_thread.start()

    def _drain_stdout(self) -> None:
        assert self.proc.stdout is not None
        while self.proc.stdout.read(4096):
            pass

    def cmd(self, line: str, delay: float = 0.04) -> None:
        assert self.proc.stdin is not None
        self.proc.stdin.write((line + "\n").encode("ascii"))
        self.proc.stdin.flush()
        if delay > 0:
            time.sleep(delay)

    def send_key(self, key_name: str, delay: float = 0.04) -> None:
        self.cmd(f"sendkey {key_name}", delay=delay)

    def send_text(self, text: str) -> None:
        for ch in text:
            if ch in KEY_MAP:
                k = KEY_MAP[ch]
            elif "A" <= ch <= "Z":
                k = f"shift-{ch.lower()}"
            else:
                k = ch
            self.send_key(k, delay=0.035)

    def send_line(self, text: str, wait: float = 0.35) -> None:
        self.send_text(text)
        self.send_key("ret", delay=wait)

    def dump_vga(self, tag: str) -> list[str]:
        vga_rel = f"{self.out_dir.as_posix()}/{tag}.vga"
        ppm_rel = f"{self.out_dir.as_posix()}/{tag}.ppm"
        vga_file = Path(vga_rel)
        if vga_file.exists():
            vga_file.unlink()
        self.cmd(f"pmemsave 0xb8000 4000 {vga_rel}", delay=0.15)
        self.cmd(f"screendump {ppm_rel}", delay=0.15)
        for _ in range(30):
            if vga_file.exists() and vga_file.stat().st_size == 4000:
                break
            time.sleep(0.05)
        raw = vga_file.read_bytes()
        lines = []
        for r in range(25):
            row_chars = []
            for c in range(80):
                ch = raw[(r * 80 + c) * 2]
                row_chars.append(chr(ch) if 32 <= ch < 127 else " ")
            lines.append("".join(row_chars).rstrip())
        return lines

    def close(self) -> None:
        try:
            if self.proc.poll() is None:
                self.cmd("quit", delay=0.1)
        except Exception:
            pass
        try:
            if self.proc.stdin:
                self.proc.stdin.close()
        except Exception:
            pass
        try:
            self.proc.wait(timeout=5)
        except Exception:
            self.proc.kill()


def assert_contains(lines: list[str], needle: str, label: str) -> None:
    joined = "\n".join(lines)
    if needle not in joined:
        print(f"[FAIL] {label}: expected {needle!r}\n--- SCREEN ---\n{joined}\n--------------")
        raise AssertionError(f"{label}: missing {needle!r}")
    print(f"[PASS] {label}: found {needle!r}")


def run_suite(iso_path: str) -> None:
    out_dir = Path("build/test_artifacts")
    q = QemuSession(iso_path, out_dir)
    try:
        # 1. 验证开机画面（含星云Logo与硬件自检结果），再等待或跳过进入 Home/Shell
        time.sleep(1.5)
        splash = q.dump_vga("00_splash")
        assert_contains(splash, "BIOS E820 RAM", "Boot splash E820 detection")
        assert_contains(splash, "CMOS RTC:", "Boot splash RTC detection")

        time.sleep(2.2)
        boot_lines = q.dump_vga("01_home")
        assert_contains(boot_lines, "QUICK DEMO COMMANDS", "Home screen")
        assert_contains(boot_lines, "nebula>", "Shell prompt")

        # 2. 系统信息、RTC 日期时间、计算器与非法参数检查
        q.send_line("version")
        assert_contains(q.dump_vga("02_version"), "NebulaOS 2.0", "version command")

        q.send_line("date")
        assert_contains(q.dump_vga("03_date"), "RTC Date:", "RTC date")

        q.send_line("time")
        assert_contains(q.dump_vga("04_time"), "RTC Time:", "RTC time")

        q.send_line("calc (12 + 8) * 3 / 2")
        assert_contains(q.dump_vga("05_calc_ok"), "= 30", "calc expression")

        q.send_line("calc 10 / 0")
        assert_contains(q.dump_vga("06_calc_div0"), "division or modulo by zero", "calc div by zero guard")

        q.send_line("nosuchcmd")
        assert_contains(q.dump_vga("07_unknown"), "Unknown command", "unknown command handling")

        # 3. 方向键历史命令 & Tab 自动补全
        q.send_key("up", delay=0.12)
        q.send_key("up", delay=0.12)
        q.send_key("ret", delay=0.3)
        assert_contains(q.dump_vga("08_history_up"), "division or modulo by zero", "Up-arrow history recall")

        q.send_text("vers")
        q.send_key("tab", delay=0.2)
        q.send_key("ret", delay=0.3)
        assert_contains(q.dump_vga("09_tab"), "NebulaOS 2.0", "Tab autocomplete")

        # 4. 线程管理：ps, pause 0 (保护), pause 1, resume 1, top
        q.send_line("pause 0")
        assert_contains(q.dump_vga("10_pause_shell"), "PROTECTED", "Shell TID 0 protection")

        q.send_line("pause 1")
        q.send_line("ps")
        ps1 = q.dump_vga("11_ps_paused")
        assert_contains(ps1, "PAUSED", "worker-a paused in ps")

        q.send_line("resume 1")
        q.send_line("top", wait=1.3)
        top1 = q.dump_vga("12_top")
        assert_contains(top1, "NEBULA THREAD MONITOR", "top live monitor")
        q.send_key("q", delay=0.3)

        # 5. 内存管理：mem, alloc, free, 防重复释放与非法释放
        q.send_line("alloc 1024 demo")
        assert_contains(q.dump_vga("13_alloc"), "Allocated block #1", "mem alloc")
        q.send_line("mem")
        assert_contains(q.dump_vga("14_mem"), "224 KB, not total RAM", "mem layout & pool")
        q.send_line("free 1")
        assert_contains(q.dump_vga("15_free"), "Freed block", "mem free")
        q.send_line("free 1")
        assert_contains(q.dump_vga("16_double_free"), "invalid block ID", "double/invalid free guard")
        q.send_line("free 0x10000")
        assert_contains(q.dump_vga("17_illegal_free"), "protected/unmanaged address", "kernel addr free guard")

        # 6. RAMFS 文件系统：touch, write, cat, cp, rename, rm
        q.send_line("touch demo.txt")
        q.send_line("write demo.txt hello nebula")
        q.send_line("cat demo.txt")
        assert_contains(q.dump_vga("18_fs_cat"), "hello nebula", "RAMFS write + cat")
        q.send_line("cp demo.txt copy.txt")
        q.send_line("rename copy.txt moved.txt")
        q.send_line("ls")
        assert_contains(q.dump_vga("19_fs_ls"), "moved.txt", "RAMFS cp + rename + ls")
        q.send_line("rm demo.txt")
        q.send_line("cat demo.txt")
        assert_contains(q.dump_vga("20_fs_rm"), "file not found", "RAMFS rm")

        # 7. 贪吃蛇游戏进入、难度选择、暂停与退出
        q.send_line("snake", wait=0.4)
        assert_contains(q.dump_vga("21_snake_menu"), "Select Difficulty", "Snake start menu")
        q.send_key("2", delay=0.4)
        assert_contains(q.dump_vga("22_snake_play"), "NEBULA / SNAKE", "Snake gameplay")
        q.send_key("spc", delay=0.2)
        assert_contains(q.dump_vga("23_snake_pause"), "PAUSED", "Snake pause")
        q.send_key("q", delay=0.4)
        assert_contains(q.dump_vga("24_snake_exit"), "nebula>", "Snake exit to shell")

        # 8. 重启测试 (reboot -> 冷启动验证RAMFS易失性)
        q.send_line("reboot", wait=3.6)
        assert_contains(q.dump_vga("25_rebooted"), "nebula>", "Reboot back to shell")
        q.send_line("cat moved.txt")
        assert_contains(q.dump_vga("26_ram_volatile"), "file not found", "RAMFS volatile across reboot")

        # 9. 补充验证 color, info, uptime, history, guess, edit 与调度器差值验证
        q.send_line("color cyan")
        assert_contains(q.dump_vga("27_color"), "Theme switched to cyan", "color theme switch")
        q.send_line("color nebula")

        q.send_line("info")
        assert_contains(q.dump_vga("28_info"), "Managed Heap Pool", "info command")

        q.send_line("uptime")
        assert_contains(q.dump_vga("29_uptime"), "ticks @ 100Hz", "uptime command")

        q.send_line("guess", wait=0.35)
        assert_contains(q.dump_vga("30_guess"), "NUMBER GUESSING GAME", "guess game launch")
        q.send_line("50")
        q.send_key("q", delay=0.1)
        q.send_key("ret", delay=0.3)

        q.send_line("edit note.txt", wait=0.35)
        assert_contains(q.dump_vga("31_editor"), "NEBULA RAMFS EDITOR", "editor launch")
        q.send_text("hello editor")
        q.send_key("ctrl-s", delay=0.35)
        q.send_line("cat note.txt")
        assert_contains(q.dump_vga("32_editor_saved"), "hello editor", "editor save to RAMFS")

        # 10. 关机测试 (shutdown -> QEMU ACPI 断电退出)
        q.send_line("shutdown", wait=0.5)
        rc = q.proc.wait(timeout=5)
        print(f"[PASS] shutdown ACPI poweroff: QEMU exited with code {rc}")

        print("\nALL AUTOMATED QEMU TESTS PASSED!")
    finally:
        q.close()


if __name__ == "__main__":
    iso = sys.argv[1] if len(sys.argv) > 1 else "NebulaOS.iso"
    run_suite(iso)
