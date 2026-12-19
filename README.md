# NebulaOS

**v2.0.2 · 32 位 x86 · C 与汇编 · BIOS 光盘引导**

NebulaOS 是一个能从 ISO 独立启动的教学操作系统。进入 `nebula>` 后，你可以暂停一个内核线程，观察其他线程如何分到更多时间片，也可以亲手制造一次内存分配失败，再用一条 `free` 命令让同样的申请成功。

[下载启动镜像](https://github.com/pascalsun100-bot/NebulaOS/raw/refs/heads/main/NebulaOS.iso) · [下载完整项目](https://github.com/pascalsun100-bot/NebulaOS/archive/refs/heads/main.zip) · [快速启动](#快速启动) · [动手实验](#动手实验) · [源码导读](#源码导读) · [构建与测试](#构建与测试)

| 启动后的交互式 Shell | `top` · 暂停一个后台线程 |
|:---:|:---:|
| [![NebulaOS 欢迎页和命令提示符](docs/evidence/v202-home.png)](docs/evidence/v202-home.png) | [![worker-a 暂停后每秒获调度次数降为零](docs/evidence/v202-top.png)](docs/evidence/v202-top.png) |
| **`mem` · 两段不相邻的空闲内存** | **`snake` · 蛇头从右边穿到左边** |
| [![两块空闲区被已分配的 beta 块隔开](docs/evidence/v202-heap.png)](docs/evidence/v202-heap.png) | [![青色蛇头出现在左边界，绿色蛇身仍在右边界](docs/evidence/wrap-right.png)](docs/evidence/wrap-right.png) |

以上均为 v2.0.2 在 QEMU 中的实际画面。点击图片可查看原图。

## 快速启动

仓库已附带 [NebulaOS.iso](NebulaOS.iso)，体验系统只需虚拟机。无需编译，也无需把镜像写入硬盘。

**Windows + QEMU**　下载完整项目并解压，安装 QEMU 后双击 [run.bat](run.bat)。脚本会在 `PATH` 中查找 `qemu-system-i386.exe` 或 `qemu-system-x86_64.exe`，也会检查几个常用安装路径。点击虚拟机窗口，切换到英文输入法。

**命令行 + QEMU**　在镜像所在目录运行以下命令。若只安装了 x86-64 版 QEMU，可将程序名换成 `qemu-system-x86_64`。

```sh
qemu-system-i386 -m 64 -boot d -cdrom NebulaOS.iso -nic none -rtc base=localtime
```

**VMware**　新建虚拟机，选择传统 BIOS、单核和 64 MiB 内存，将 ISO 挂载到虚拟光驱并从光驱启动。该配置供参考，本版验证环境为 Linux + QEMU。

出现 `nebula>` 后，逐行输入以下命令。按 `Tab` 补全命令，用 ↑ 和 ↓ 浏览历史，输入 `home` 返回欢迎页。

```text
version
info
help
```

`version` 应显示 **2.0.2**。`info` 会分别列出 BIOS E820 探测到的可用内存和内核管理的 **224 KiB** 固定堆。下面的内存实验只使用这个堆。

## 动手实验

### 1. 暂停线程，观察时间片如何重新分配

输入 `ps` 查看快照，再输入 `top`。依次按下表操作，每次等待约两秒，让计数稳定。监控界面中的按键无需回车。

| 操作 | 参与轮转的线程数 | 每个活跃线程的 `SL/s` 预期值 |
|---|---:|---:|
| 刚进入 `top` | 4 | 约 25 |
| 按 `1` 暂停 worker-a | 3 | 约 33～34 |
| 再按 `2` 暂停 worker-b | 2 | 约 50 |
| 再按 `3` 暂停 watchdog | 1 | 约 100 |

PIT 每约 10 ms 触发一次时钟中断。调度器跳过暂停的线程，每秒约 100 次调度机会由其余线程轮流获得。`SLICES` 记录累计获调度次数，`SL/s` 表示最近约一秒的增量。只剩 Shell 时，调度器会连续选中同一线程。此时读数接近 100，表示每秒约 100 次调度，无法由此推算 CPU 占用率。

按 `0` 验证 Shell 保护，再依次按 `1`、`2`、`3` 恢复后台线程，按 `q` 退出。若已退出，可在 Shell 中逐条运行 `resume 1`、`resume 2`、`resume 3`。

### 2. 还有 196,464 字节，为什么申请 190,000 字节会失败？

从刚启动的空堆开始。若此前已经分配过内存，请以 `alloc` 返回的实际编号替换下方的 `1`、`2`、`3`。

```text
alloc 16384 alpha
alloc 32768 beta
free 1
mem
alloc 190000 gamma
```

最后一条命令应当失败。对照 [此时的内存分布](docs/evidence/v202-heap.png)，空闲区分别有 16,384 和 180,080 字节，中间隔着仍在使用的 `beta`。分配器需要一块连续空间，两块相加虽够大，任何一块单独都放不下 `gamma`。这就是**外部碎片**。

```text
free 2
mem
alloc 190000 gamma
free 3
```

释放 `beta` 后，分配器合并相邻空闲块。`mem` 显示一块 229,328 字节的可用空间，同样的申请现在成功。224 KiB 等于 229,376 字节，差出的 48 字节是首个块头。

### 3. 验证文件副本与重启后的状态

```text
write note.txt hello
cp note.txt copy.txt
write -a note.txt 2026
cat note.txt
cat copy.txt
```

原文件输出 `hello2026`，副本仍输出 `hello`。还可以用 `edit note.txt` 打开全屏编辑器，按 `Ctrl+S` 保存，按 `Esc` 放弃编辑。

> **重启会清空当前会话的文件。** RAMFS 最多容纳 32 个文件，每个文件最多 511 字节。确认没有需要保留的内容后，输入 `reboot`。重启后执行 `ls` 会看到内置的 `readme.txt`，执行 `cat copy.txt` 会收到文件不存在的提示。

### 4. 在四边相连的地图上玩贪吃蛇

输入 `snake`，按 `2` 选择普通难度。保持初始方向直行，观察青色蛇头从右边穿出、在同一行的左边出现。上下边界同样相通，穿越后方向不变，撞到自身仍会结束。

| 操作 | 按键 |
|---|---|
| 选择难度 | `1` 简单、`2` 普通、`3` 困难 |
| 转向 | 方向键或 `WASD` |
| 暂停或继续 | 空格 |
| 结束后重开、返回 Shell | `R` 或 `Enter` 重开，`Q` 退出 |

地图宽 36 格、高 17 格。[移动函数 `next_head`](apps/snake.c) 先把位置拆成行和列，只对移动方向所在的坐标取模。这样从最右一格向右走会回到**本行**起点，避免直接给一维下标加 1 而走到下一行。

[向右穿越](docs/evidence/wrap-right.png) · [向左穿越](docs/evidence/wrap-left.png) · [向上穿越](docs/evidence/wrap-up.png) · [向下穿越](docs/evidence/wrap-down.png)

### 其他常用命令

| 输入 | 观察结果 |
|---|---|
| `calc (12+8)*3/2`、`calc 10/0`、`calc 50000*50000` | 依次返回 30、除零提示和 32 位有符号整数溢出提示。 |
| `date`、`time`、`uptime` | 对照虚拟机的日期、时刻和本次开机时长。 |
| `color amber`、`color nebula` | 切换到琥珀色主题，再恢复默认配色。 |
| `guess` | 在 7 次机会内猜出 1 到 100 之间的整数。 |

## 源码导读

NebulaOS 采用单核、单体内核设计。四个内核线程各有独立的栈，共享 Ring 0 地址空间。驱动、Shell 和应用都在内核态执行，当前没有用户态进程隔离。`watchdog` 用于演示后台心跳计数，尚未实现超时复位。

| 想弄清的问题 | 从这些文件读起 |
|---|---|
| BIOS 怎样把控制权交给 C 代码？ | [boot.S](boot/boot.S) 读取 E820 内存布局、装载内核并进入保护模式。[entry.S](boot/entry.S) 清零 BSS，调用 [kmain](kernel/kmain.c)。 |
| 时钟中断怎样切换线程？ | [idt.c](kernel/idt.c) 配置中断入口与 PIT。[entry.S](boot/entry.S) 的 `irq0` 保存现场，[sched.c](scheduler/sched.c) 的 `schedule` 返回下一线程的栈指针，汇编恢复现场并执行 `iret`。 |
| 键盘输入怎样变成屏幕输出？ | [keyboard.c](drivers/keyboard.c) 解析扫描码，[shell.c](shell/shell.c) 处理历史、补全与命令分发，[vga.c](drivers/vga.c) 写入 80 × 25 文本显存。 |
| 空闲块怎样分裂和合并？ | [heap.c](memory/heap.c) 用双向链表管理堆，按首次适应策略查找空间，采用 16 字节对齐。 |
| 编辑器的内容保存在哪里？ | [editor.c](apps/editor.c) 处理编辑缓冲区，[ramfs.c](filesystem/ramfs.c) 管理文件名、数据和槽位。 |
| 如何制作可引导的光盘镜像？ | [image.py](scripts/image.py) 将引导程序与内核打包成支持 El Torito 引导的 ISO。 |

## 构建与测试

以下步骤适合修改源码后复现结果。重新构建会覆盖项目根目录中的 `NebulaOS.iso`。

### 从源码构建

```sh
git clone https://github.com/pascalsun100-bot/NebulaOS.git
cd NebulaOS
```

- **Linux** 需要 GNU Make、支持 `-m32` 的 GCC、GNU Binutils 和 Python 3。执行 `make -B` 完整构建，执行 `make run` 启动 QEMU。
- **Windows** 需要支持 `-m32` 的 MSYS2 GCC、Binutils 和可用的 `python` 命令。运行 [build.bat](build.bat)，成功后运行 [run.bat](run.bat)。已有 ISO 时，启动脚本会直接使用它，修改源码后请先重新构建。

### 运行回归测试

在 Linux 项目根目录完成构建后，使用 Python 3.10 或更高版本，并确保 `qemu-system-i386` 在 `PATH` 中。以下测试无需图形窗口。

```sh
python3 scripts/test_qemu.py
python3 scripts/test_extra.py
python3 scripts/test_wrap.py
```

| 测试 | v2.0.2 实测结果 | 验证方法 |
|---|---|---|
| [系统回归](scripts/test_qemu.py) | [36 项通过](docs/evidence/wrap-suite.log) | 模拟键盘输入，读取 VGA 文本，检查冷启动、Shell、应用、重启和关机等行为。 |
| [边界与状态](scripts/test_extra.py) | [20 项通过](docs/evidence/wrap-extra.log) | 比较线程计数、堆块分布、文件内容、整数溢出提示和关机退出码。 |
| [地图回绕](scripts/test_wrap.py) | [四个方向和退出均通过](docs/evidence/wrap-test.log) | 读取 VGA 颜色属性，同时检查跨界前后的蛇头坐标与相邻蛇身位置。 |

另有两个可在宿主机运行的 C 测试。[RTC 测试](scripts/test_rtc.c) 检查小时制与编码转换，[网格测试](scripts/test_snake_grid.c) 覆盖 612 个位置 × 4 个方向的 2,448 种单步移动，以及跨界自撞和尾格腾空两种情况。成功时两者都返回 0。

```sh
gcc -Wall -Werror -Iinclude scripts/test_rtc.c -o build/test_rtc
./build/test_rtc
gcc -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections -Iinclude scripts/test_snake_grid.c -o build/check-grid
./build/check-grid
```

<details>
<summary>复现环境与常见问题</summary>

- 本版在 Linux、GCC 14.2.0、QEMU 10.0.13 下验证。[构建记录](docs/evidence/wrap-build.log) 中内核二进制为 26,092 字节，完整 ISO 为 176 KiB。Windows、VMware 和 WSL 尚未复测本版。
- **无法从光盘引导**　检查虚拟机是否选择传统 BIOS、虚拟光驱是否已连接，以及光驱的启动顺序。
- **时间相差数小时**　检查启动参数是否包含 `-rtc base=localtime`。`time` 读取虚拟 RTC，`uptime` 根据时钟中断累计运行时长。
- **自动化检查偶发超时**　脚本按时间发送按键，宿主机负载会影响采样时机。查看 `build/test_artifacts/`、`extra_evidence/` 和 `build/wrap/` 下对应失败步骤的截图与显存记录。

</details>

## 更多资料

| 使用场景 | 文档 |
|---|---|
| 查阅命令、快捷键和参数 | [命令手册](docs/manual.md) · [课堂测试指令与讲解](docs/NebulaOS_v2.0.2_测试指令与讲解.txt) |
| 准备课堂演示 | [一分钟与三分钟演示流程](docs/demo_guide.md) · [答辩 20 问](docs/qa_20.md) |
| 深入阅读实现与验证过程 | [系统架构和内存布局](docs/architecture.md) · [测试报告与历史记录](docs/test_report.md) |

项目使用 AI 辅助开发和复核。课堂展示时，请按课程要求说明个人实现、验证过程及 AI 辅助范围。
