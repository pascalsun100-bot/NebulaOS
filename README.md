# NebulaOS

**v2.0.2 · 32 位 x86 保护模式 · C 与汇编 · BIOS 光盘引导**

NebulaOS 是一个可以从 ISO 独立启动的教学操作系统。它有自己的引导程序、单体内核和交互式 Shell。镜像不依赖 Debian 或 Linux 内核。QEMU 提供虚拟 CPU 和外设，启动后由 NebulaOS 自己处理时钟中断、键盘输入和线程调度。

[下载启动镜像](https://github.com/pascalsun100-bot/NebulaOS/raw/refs/heads/main/NebulaOS.iso) · [下载完整项目](https://github.com/pascalsun100-bot/NebulaOS/archive/refs/heads/main.zip) · [系统架构](#系统架构) · [快速启动](#快速启动) · [31 条命令](#命令参考) · [动手实验](#动手实验) · [源码导读](#源码导读) · [构建与测试](#构建与测试) · [发展路线](#发展路线) · [更多资料](#更多资料)

## 设计目标

项目把操作系统原理做成可以重复的实验。读者可以先用命令改变系统状态，再对照运行结果阅读源码。例如，`mem` 显示还有 196,464 字节空闲时，申请 190,000 字节为什么会失败？在[动手实验](#动手实验)的第二节中，释放中间的一块内存，再执行相同的申请，就能看到连续空间对分配结果的影响。

## 项目特色

- **线程调度**　四个内核线程参与时间片轮转。用 `top` 暂停某个线程，可以同时观察它的工作计数和其余线程每秒获调度的次数。
- **内存布局**　`mem` 分开展示 BIOS 探测的内存和 224 KiB 内核堆，并列出每个堆块的地址、大小、状态与标签。
- **自动化验证**　测试脚本向 QEMU 发送按键，读取 VGA 显存中的字符和颜色，验证命令输出以及贪吃蛇跨越边界时的位置。

## 应用场景

| 场合 | 建议怎么用 |
|---|---|
| 操作系统课堂演示 | 用 [三分钟演示卡](docs/demo_guide.md) 依次展示线程暂停、堆块合并和文件复制。 |
| 课程设计与项目答辩 | 选一个现象，从命令追踪到 C 函数与汇编入口，再用 [答辩 20 问](docs/qa_20.md) 检查自己能否解释实现。 |
| 408 复习与上机练习 | 先推算线程调度频率、最大连续空闲块或数组下标，再运行命令验证。 |
| 系统编程实验 | 在源码副本中修改调度或分配逻辑，重新构建 ISO，用回归测试比较结果。 |

### 408 知识点对照

| 科目 | 知识点 | 可验证的问题 |
|---|---|---|
| 数据结构 | 循环队列、双向链表、二维坐标与一维下标 | [键盘缓冲区](drivers/keyboard.c) 如何区分队满和队空？[蛇头](apps/snake.c) 越过右边界时为什么能停留在原行？ |
| 计算机组成原理 | 中断、寄存器现场、端口 I/O、显存 | [时钟中断入口](boot/entry.S) 切换 `ESP` 后，`iret` 会恢复哪个线程的执行位置？ |
| 操作系统 | 时间片轮转、首次适应、外部碎片、文件生命周期 | 分别使用 `top`、`mem` 和 `ls`，结合下方实验观察调度、分配与重启造成的变化。 |
| 计算机网络 | 当前版本未覆盖 | 系统尚未实现网卡驱动和网络协议栈。 |

## 运行截图

| 启动后的交互式 Shell | `top` · 暂停一个后台线程 |
|:---:|:---:|
| [![NebulaOS 欢迎页和命令提示符](docs/evidence/v202-home.png)](docs/evidence/v202-home.png) | [![worker-a 暂停后每秒获调度次数降为零](docs/evidence/v202-top.png)](docs/evidence/v202-top.png) |
| **`mem` · 两段不相邻的空闲内存** | **`snake` · 蛇头从右边穿到左边** |
| [![两块空闲区被已分配的 beta 块隔开](docs/evidence/v202-heap.png)](docs/evidence/v202-heap.png) | [![青色蛇头出现在左边界，绿色蛇身仍在右边界](docs/evidence/wrap-right.png)](docs/evidence/wrap-right.png) |

以上均为 v2.0.2 在 QEMU 中的实际画面。点击图片可查看原图。

## 系统架构

传统 BIOS 从光盘载入由 [boot.S](boot/boot.S) 汇编而成的引导程序。引导程序读取 E820 内存布局，载入内核并切换到保护模式。[entry.S](boot/entry.S) 清零 BSS 后调用 [kmain](kernel/kmain.c)，完成初始化后进入 Shell。

下图展示运行时的两条中断路径。时钟中断触发调度器选择下一个线程。键盘中断把输入放入缓冲区，供 Shell 或当前应用读取。

```mermaid
flowchart TD
    PIT["PIT 时钟 · 约 100 Hz"] -->|IRQ0| TIMER["保存寄存器现场"]
    TIMER --> SCHED["轮转调度器"]
    SCHED -->|切换栈并恢复现场| THREAD["被选中的线程"]
    THREAD --> SH["Shell 线程"]
    THREAD --> WORK["三个后台线程"]
    KEY["PS/2 键盘"] -->|IRQ1| BUF["扫描码解析与环形缓冲区"]
    BUF -->|读取按键| SH
    SH -->|mem / alloc / free| HEAP["内核堆"]
    SH -->|文件命令| FS["RAMFS"]
    SH --> APP["编辑器与游戏"]
    APP -->|编辑器读写| FS
    SH --> VGA["VGA 文本显存"]
    APP --> VGA
```

四个线程各有独立的栈，共享同一个 Ring 0 地址空间。图中的编辑器与游戏由 Shell 线程调用，运行期间后台线程仍可获调度。详见 [系统架构与内存布局](docs/architecture.md)。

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

## 命令参考

共 **31 条**，与 [Shell 命令表](shell/shell.c) 一一对应。展开任一组即可查看用法。在 `nebula>` 后输入示例并回车，省略提示符。`<…>` 表示需要替换的参数，`[…]` 表示可选项。示例按需选用，尤其注意 `rm`、`reboot` 和 `shutdown` 的影响。

<details>
<summary><strong>系统信息与终端 · 12 条</strong>　查看硬件、时间、命令历史和计算结果</summary>

| 用法 | 示例 | 作用 |
|---|---|---|
| `help` | `help` | 按功能列出内置命令。 |
| `clear` | `clear` | 清空终端显示区。 |
| `home` | `home` | 重新显示欢迎页和演示提示。 |
| `info` | `info` | 显示内核、堆、栈、E820 内存及中断配置。 |
| `version` | `version` | 查看版本号和处理器运行模式。 |
| `uptime` | `uptime` | 查看开机时长、秒数与 PIT 节拍数。 |
| `date` | `date` | 从虚拟 RTC 读取日期。 |
| `time` | `time` | 从虚拟 RTC 读取时刻。 |
| `echo <文本>` | `echo hello` | 输出给定文本。 |
| `color [主题]` | `color amber` | 切换配色。省略参数可查看当前主题和可选项。 |
| `history` | `history` | 查看最近输入的命令，最多保留 16 条。 |
| `calc <表达式>` | `calc (12+8)*3/2` | 整数运算，示例结果为 30。支持括号、负数及 `+ - * / %`。 |

主题可选 `nebula`、`cyan`、`green`、`amber`、`classic`。用 `calc 10/0` 和 `calc 50000*50000` 分别检查除零与 32 位有符号整数溢出提示。

</details>

<details>
<summary><strong>线程与内存 · 7 条</strong>　暂停线程、查看堆、申请与释放内存</summary>

| 用法 | 示例 | 作用 |
|---|---|---|
| `ps` | `ps` | 查看线程编号、状态、累计调度次数、工作计数和栈指针。 |
| `top` | `top` | 实时监控线程。按 `1`、`2`、`3` 切换对应线程状态，按 `q` 或 `Esc` 返回。 |
| `pause <TID>` | `pause 1` | 暂停后台线程。尝试暂停 TID 0 会触发 Shell 保护。 |
| `resume <TID>` | `resume 1` | 让暂停的线程重新参与轮转。 |
| `mem` | `mem` | 查看 E820 内存统计、堆使用量、分布图和块明细。 |
| `alloc <字节数> [标签]` | `alloc 1024 demo` | 分配连续内存，返回块编号和数据起始地址。 |
| `free <编号或地址>` | `free 1` | 释放指定块，并尝试合并相邻空闲块。也接受以 `0x` 开头的数据起始地址。 |

线程编号与堆块编号彼此独立。用 `ps` 查线程编号，用 `mem` 查当前仍在使用的堆块。释放时只使用本次分配返回的编号或地址。

</details>

<details>
<summary><strong>内存文件系统 · 7 条</strong>　创建、读写、复制、改名和删除文件</summary>

| 用法 | 示例 | 作用 |
|---|---|---|
| `ls` | `ls` | 列出文件、字节数和已用槽位。 |
| `touch <文件>` | `touch note.txt` | 创建空文件，重名时拒绝创建。 |
| `write [-a] <文件> <文本>` | `write note.txt hello` | 创建或覆盖文件。用 `write -a note.txt 2026` 追加文本。 |
| `cat <文件>` | `cat note.txt` | 输出文件内容。 |
| `cp <源文件> <新文件>` | `cp note.txt copy.txt` | 创建独立副本，目标文件名须未被占用。 |
| `rename <旧名> <新名>` | `rename copy.txt old.txt` | 改名并保留内容，目标文件名须未被占用。 |
| `rm <文件>` | `rm old.txt` | 删除该文件并释放槽位。 |

文件名最长 23 个字符，不含空格。单文件最多 511 字节。录入多行文本时可以使用 `edit`。

</details>

<details>
<summary><strong>内置应用 · 3 条</strong>　编辑器、猜数字、贪吃蛇</summary>

| 用法 | 示例 | 作用 |
|---|---|---|
| `edit <文件>` | `edit note.txt` | 编辑 RAMFS 文件。按 `Ctrl+S` 保存并退出，按 `Esc` 放弃本次修改。 |
| `guess` | `guess` | 在 7 次机会内猜出 1～100 的整数。输入 `q` 后回车或按 `Esc` 退出。 |
| `snake` | `snake` | 在四边相连的地图上移动。按 `1`、`2`、`3` 选难度，空格暂停，`q` 退出。 |

</details>

<details>
<summary><strong>重启与关机 · 2 条</strong>　会丢失本次会话的 RAMFS 文件</summary>

| 用法 | 示例 | 作用 |
|---|---|---|
| `reboot` | `reboot` | 请求复位虚拟机，重新从镜像启动。 |
| `shutdown` | `shutdown` | 请求虚拟机断电。若虚拟硬件未响应，等待屏幕提示后关闭虚拟机窗口。 |

</details>

**Shell 快捷键**　`Tab` 补全命令，`↑` / `↓` 浏览历史，`Backspace` 删除末尾字符，`Esc` 或 `Ctrl+U` 清空当前行，`Ctrl+L` 清屏并保留输入，`Ctrl+C` 取消本行并换行。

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

先执行 `mem`，确认只有一个 229,328 字节的空闲块。如果之前有过分配，块编号可能不同，请以 `alloc` 返回的实际编号替换下方的 `1`、`2`、`3`。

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

## 源码导读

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

## 当前局限

- **隔离与权限**　驱动、文件服务、Shell 和应用都在内核态执行。暂停保护只阻止通过命令挂起 Shell，无法隔离应用对内核内存的访问。
- **内存与存储**　分配器只管理固定堆，尚未实现分页和独立进程地址空间。RAMFS 使用单独的静态文件数组，写入文件不会增加 `mem` 显示的堆用量，也不会写回 ISO。
- **硬件与可靠性**　目标环境为单核 x86、传统 BIOS、PS/2 键盘与 VGA 文本模式。`watchdog` 只记录心跳，尚未实现超时检测和自动复位。

## 发展路线

以下是可供继续实验的方向。v3.x 与 v4.x 为候选规划，尚未实现，也没有承诺发布时间。

| 阶段 | 目标 | 如何验证 |
|---|---|---|
| **v2.0.2 · 当前版本** | 观察内核线程、堆块和 RAMFS 的状态变化 | 复现本页四个实验，对照 [QEMU 测试记录](docs/test_report.md)。 |
| **v3.x · 用户态与内存隔离** | 引入分页、Ring 3、系统调用和 ELF 程序装载 | 运行两个拥有独立地址空间的程序。一个程序发生访问错误后，另一个程序与 Shell 仍能运行。 |
| **v4.x · 系统安全实验** | 探索文件访问控制和操作审计 | 用不同权限的进程读取同一文件，核对允许、拒绝结果与审计记录。 |

## 更多资料

| 使用场景 | 文档 |
|---|---|
| 查阅命令、快捷键和参数 | [命令手册](docs/manual.md) · [课堂测试指令与讲解](docs/NebulaOS_v2.0.2_测试指令与讲解.txt) |
| 准备课堂演示 | [一分钟与三分钟演示流程](docs/demo_guide.md) · [答辩 20 问](docs/qa_20.md) |
| 深入阅读实现与验证过程 | [系统架构和内存布局](docs/architecture.md) · [测试报告与历史记录](docs/test_report.md) |

项目使用 AI 辅助开发和复核。课堂展示时，请按课程要求说明个人实现、验证过程及 AI 辅助范围。
