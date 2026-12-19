# NebulaOS 2.0.2｜贪吃蛇四边回绕版

NebulaOS 是一个用 C 和汇编编写的 32 位 x86 教学操作系统。可以在 Shell 中观察时间片轮转调度、分配和释放内核堆内存，以及读写内存文件系统 RAMFS。

仓库包含源码、[可启动镜像](NebulaOS.iso)、构建脚本和演示资料。克隆仓库或下载并解压 ZIP 后即可使用现成的 ISO。修订版在 Linux 上用 QEMU 验证，未在 Windows、VMware 或 WSL 实测。

## 直接体验卷筒地图

双击 `run.bat`，输入 `snake` 回车，按 `2` 开始。保持直行约 4 秒，蛇头从右边越界后会在同一行左侧出现。上下方向也相通。所有难度默认启用，标题栏显示 WRAP，撞到自身仍会结束。

## 先在演示电脑试跑

1. Windows 已安装 QEMU 时，双击本目录的 `run.bat`。脚本会检查 PATH 和原项目的常用安装目录。切到英文输入法，点击虚拟机窗口。
2. 输入 `version`，确认显示 2.0.2。输入 `top`，按 1，等待两秒，再按 1 恢复，按 q 退出。输入 `pause 0`，应收到保护提示。
3. 输入 `calc 50000*50000`，应提示溢出。输入 `alloc 1024 demo` 再输入 `mem`，观察分布条第一格。根据返回编号释放内存。正式演示前重新启动，清空本次实验状态。

如果用 VMware，选传统 BIOS、单核、64 MiB 内存，从虚拟光驱挂载本目录的 NebulaOS.iso。只需虚拟光驱，无需把镜像写入实体磁盘。

命令行启动可用以下命令。

```sh
qemu-system-i386 -m 64 -boot d -cdrom NebulaOS.iso -nic none -rtc base=localtime
```

## 复现与检查

在源码副本中执行构建，会重新生成同名 ISO。Windows 需要支持 -m32 的 MSYS2 GCC、Binutils 和 Python 3，使用 build.bat。Linux 需要 GNU Make、支持 -m32 的 GCC、GNU Binutils 和 Python 3，执行以下命令。运行测试时需要 QEMU，测试脚本会创建截图目录。建议 Python 3.10 或更高版本。

```sh
make -B
python3 scripts/test_qemu.py
python3 scripts/test_extra.py
python3 scripts/test_wrap.py
gcc -Wall -Werror -Iinclude scripts/test_rtc.c -o build/test_rtc
./build/test_rtc
```

RTC 单元测试返回码 0 表示通过。QEMU 测试使用定时按键模拟和 VGA 文本读取，宿主负载过高可能影响时序。原套件检查屏幕关键字，补充套件比较多次采样值、清屏后的命令输出和关机退出码。

## 随附资料

- [课堂测试指令与讲解](docs/NebulaOS_v2.0.2_测试指令与讲解.txt)
- [三分钟演示流程及一分钟简版](docs/demo_guide.md)
- [源码导读和内存布局](docs/architecture.md)
- [答辩 20 问](docs/qa_20.md)
- [命令手册](docs/manual.md)
- [复核报告与证据](docs/test_report.md)

程序仅含本次修订版，不含旧版备份或预编译的 Windows 中间文件。项目采用 AI 辅助开发和复核，按课程要求说明个人实现、验证及 AI 辅助的范围。
