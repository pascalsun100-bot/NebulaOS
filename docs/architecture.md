# NebulaOS v2.0.2｜系统架构与核验要点

根据 v2.0.2 源码和 QEMU 检查结果整理。启动界面的 A20=REQ 表示引导程序执行了开启流程，未进行独立的地址回绕测试。

## 1. 系统边界

目标平台为单核 32 位 x86，使用传统 BIOS 和 El Torito 光盘引导。驱动、文件服务、Shell 和应用共享 Ring 0 地址空间。按这套设计可称为小型单体教学内核。使用虚拟机时，固件、设备和物理地址均从来宾系统角度描述。

## 2. 从镜像到 C 内核

| 阶段 | 设计中的工作 | 核验位置 |
|---|---|---|
| 镜像构建 | 制作无模拟引导光盘，配置初始 4 个 512 B 单位，按项目约定回填 Boot Info Table | scripts/image.py |
| 固件引导 | 固件读取引导目录，将 2048 B 初始代码装入 0x7C00 | ISO 引导目录 |
| 16 位阶段 | 保存 DL，设置文本模式，尝试开启 A20，用 INT 15h E820h 获取内存布局，设计最多保存 16 条记录 | boot/boot.S、include/bootinfo.h |
| 读入内核 | 由 INT 13h AH=42h 分 4 批，每批读取 16 个 2048 B 光盘块，目标从 0x10000 开始 | boot/boot.S、scripts/image.py |
| 切换模式 | 装载 GDT，设置 CR0.PE，远跳转，建立数据段与栈 | boot/boot.S、boot/entry.S |
| 进入内核 | 清零 BSS，调用 kmain，初始化各模块并在中断入口准备好后开中断 | boot/entry.S、kernel/kmain.c |

初始加载量与后续光盘块采用不同的计量单位。128 KiB 是按读取次数推算的装载窗口，实际内核文件大小需要查看构建产物。若固定读取全部 64 个块，还需检查打包时是否预留足够的镜像空间。

## 3. 地址布局

采用左闭右开区间，大小等于终点减起点。所有地址为十六进制。

| 区间 | 大小 | 用途 |
|---|---:|---|
| [0x00000, 0x00500) | 1280 B | 实模式中断向量表及 BIOS 数据区 |
| [0x05000, 0x05190) | 400 B | boot_info 包含 16 B 头部和 16 条各 24 B 的 E820 记录 |
| [0x07C00, 0x08400) | 2 KiB | 引导代码及 GDT，进入保护模式后仍保留 |
| [0x10000, 0x30000) | 128 KiB | 固定读盘覆盖窗口 |
| [0x10000, __bss_end) | 由链接确定 | 内核运行时静态区，和装载窗口有重叠，两者不相加 |
| [0x38000, 0x70000) | 224 KiB | 固定内核堆，含块头与对齐开销 |
| [0x70000, 0x80000) | 64 KiB | 主线程栈预留区，栈向低地址生长 |
| [0xB8000, 0xB8FA0) | 4000 B | 80 × 25 文本显示区，每格两字节 |

E820 记录包括可用区和保留区。汇总容量时需区分类型，并检查记录是否截断。链接时检查静态区与堆边界，运行时还应确认堆和栈落在可用范围内。链接断言不能防止运行时栈溢出。

## 4. 时钟、键盘与线程

- IDT 提供中断和异常的处理入口。8259A 主从 PIC 映射到向量 32–47，设计启用 IRQ0 和 IRQ1。
- PIT 通道 0 分频值为 11932，名义频率约 100 Hz。每个时钟节拍触发一次调度机会。
- 设计包含 shell、worker-a、worker-b、watchdog 四个内核线程。每个线程有自己的栈。watchdog 和另外两个后台线程执行相同的 worker_entry，循环计数并执行 hlt。当前没有超时检测与自动复位机制。
- 同级时钟中断时，CPU 保存 EFLAGS、CS、EIP。pushal 再保存通用寄存器现场。schedule 保存旧栈指针，跳过暂停项，返回下一线程的栈指针。汇编切换 ESP，popal 跳过 ESP 槽并恢复其余七个寄存器，iret 恢复执行位置与标志。
- IRQ1 处理键盘扫描码。方向键和普通字母转换为不同输入事件，由 Shell 或应用解释。

## 5. 设备与服务

| 模块 | 设计要点 | 演示入口 |
|---|---|---|
| drivers/vga.c | 直接操作文本显存，支持滚屏和主题 | color |
| kernel/rtc.c | 访问来宾 RTC，处理格式与更新窗口 | date、time |
| scheduler/sched.c | 轮转调度，保留暂停线程现场 | ps、top |
| memory/heap.c | 双向链表、首次适配、16 字节对齐、分裂与相邻块合并 | mem、alloc、free |
| filesystem/ramfs.c | 32 个文件槽位，每个最多 511 字节，重启后不保留用户文件 | ls、cat、cp |

## 6. 技术参考

- [Intel 处理器开发手册](https://cdrdv2-public.intel.com/874240/325462-090-sdm-vol-1-2abcd-3abcd-4.pdf)　查找 First Instruction Executed、POPA/POPAD、IRET。
- [ACPI 6.6 系统地址映射接口](https://uefi.org/specs/ACPI/6.6/15_System_Address_Map_Interfaces.html)　查阅 E820 返回类型。
- [QEMU 运行参数](https://www.qemu.org/docs/master/system/invocation.html)　查阅 -rtc 设置。
