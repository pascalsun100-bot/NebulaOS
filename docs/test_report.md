# NebulaOS 2.0.2｜贪吃蛇四边回绕验证

本次修改位于 apps/snake.c。next_head 将一维位置拆成行列，按移动方向在对应维度取模后重新编码。食物和自撞检查都使用回绕后的位置。三个难度共用同一套移动逻辑。

## QEMU 10.0.13 实测

以 Normal 难度运行，在 VGA 显存采样中核对蛇头及身后第一节的位置。坐标起点为左上角 (0, 0)。

| 移动方向 | 出口 | 入口 | 跨界后的画面 |
|---|---|---|---|
| 向右 | (35, 8) | (0, 8) | [右到左](evidence/wrap-right.png) |
| 向上 | (4, 0) | (4, 16) | [上到下](evidence/wrap-up.png) |
| 向左 | (0, 12) | (35, 12) | [左到右](evidence/wrap-left.png) |
| 向下 | (31, 16) | (31, 0) | [下到上](evidence/wrap-down.png) |

[四向穿越与退出](evidence/wrap-test.log)、[原有 36 项检查](evidence/wrap-suite.log)、[20 项补测](evidence/wrap-extra.log) 均通过。内核大小为 26,092 字节。测试平台为 Linux，未在 Windows 或 VMware 复测。

另用 C 单元测试覆盖 612 个位置的全部 2448 种单步移动，并验证跨界后碰到蛇身及进入即将腾空的尾格两种情况。以下命令在 Linux 项目根目录运行，首条命令需要 QEMU。

```sh
python3 scripts/test_wrap.py
gcc -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections -Iinclude scripts/test_snake_grid.c -o build/check-grid
./build/check-grid
```

---

以下为上一版的历史记录，原有截图和哈希值仅对应 2.0.1。

# NebulaOS 2.0.1｜独立复核报告

2026 年 12 月 19 日。测试平台为 Linux、GCC 14.2.0、QEMU 10.0.13（i386，64 MiB，虚拟光盘，网络禁用）。通过 Monitor 发送按键、读取 VGA 显存并核对输出。Windows 批处理、VMware、WSL、实体电脑启动均未在本次复核中运行。

## 复现结果

| 测试对象 | 内核二进制 | 原脚本检查 | 证据 |
|---|---:|---:|---|
| 上传包中的 v2.0 ISO | 30,948 B | 36/36 | [上传镜像日志](evidence/v2-upload.log) |
| v2.0 源码在 Linux 全新构建 | 26,028 B | 36/36 | [重编译日志](evidence/v2-linux.log) |
| 修订版 v2.0.1 | 25,964 B | 36/36 | [编译记录](evidence/makefinal.log) · [测试日志](evidence/suite-final.log) |

上传包内备用 v1.0 镜像与原始 v1.0 镜像逐字节相同。Windows 版和 Linux 版的链接方式、工具链不同，未宣称二进制相同。原套件共 35 次屏幕字符串检查和一次关机退出记录。部分字符串也可能来自命令回显或历史输出，关机项原脚本只打印退出码，本次三次退出码均为 0。原报告以 30 行归纳 36 个检查点。

修订版 [20 项补测](evidence/extra-final.log) 全部通过。另用 scripts/test_rtc.c 独立运行 RTC 小时转换函数，覆盖 24 个小时、两种数字编码与两种时间制式共 96 个输入，全部符合预期。该单元测试未模拟完整 RTC 芯片。

## 原版问题与修订

- [原版边界测试](evidence/v2-boundary.log) 中，50000 × 50000 超出有符号 32 位整数范围，原计算器显示 -1794967296。shell/shell.c 改用 GCC 内建乘法溢出检查。修订版正确拒绝该乘积，46340 × 46340 仍得到 2147395600。[计算器截图](evidence/16_calc.png)
- 原内存条可被同一格中的后续空闲块覆盖。memory/heap.c 改为一格中只要存在已分配区域就着色，详细字节数以表格为准。申请 1024 B 后显示一格，释放后恢复。[小块截图](evidence/17_map.png)
- 原版引导代码执行 A20 开启流程后直接将状态字段置为 1。修订版在 boot/boot.S、include/bootinfo.h 和 shell/shell.c 中改为记录请求标记，显示 A20=REQ。没有额外做地址回绕探测。启动画面的固定 OK 标签也不能代替设备逐项诊断。
- kernel/rtc.c 修正 12 AM 和 12 PM 的换算。启动和构建脚本先切换到脚本所在目录。版本号更新为 2.0.1。

## 上课可直接解释的现象

修订版按 1 暂停 worker-a，[第一次采样](evidence/02_pause.png) 和 [第二次采样](evidence/03_pause_later.png) 的 SLICES 均为 151，WORK 均为 155。worker-b 的 SLICES 从 158 增到 243。[恢复后](evidence/04_resume.png) worker-a 的 SLICES 增至 208。数值随采样时刻变化。四个线程均可运行时每线程约 25 次/秒，暂停一个后其余线程约 33 至 34 次/秒。SL/s 按不少于 100 个时钟节拍的采样窗口计算差值，属于近似值。

源代码演示顺序为 kernel/idt.c 的 idt_init、boot/entry.S 的 irq0、scheduler/sched.c 的 schedule，再回到 irq0 中写入 ESP 和 iret 的位置。三个后台线程都执行 worker_entry。watchdog 只是一个计数线程。top 中按 0 只显示提示，命令行 pause 0 会进入实际的 sched_pause 检查。

[申请两块后](evidence/07_alloc.png) 可用量为 180080 B。释放第一块后，新申请的 1024 B 复用了 0x38030，符合首次适配。全部释放后，[内存明细](evidence/10_merged.png) 恢复到 1 个空闲块，229328 B 可用。224 KiB 总计 229376 B，差值 48 B 是块头。RAMFS 使用独立静态数组，文件写入不会消耗这块堆。重启前清屏并读取保留下来的副本，重启后同名文件查询失败，验证了易失性。

[开机画面](evidence/00_splash.png) · [命令行主页](evidence/01_home.png) · [原 v2.0 独立补测](evidence/v2-extra.log)

修订版镜像 SHA-256 为 `3f690378ab5bb5b6b4421187d7e7b229b5aee211c318dd208c638afa0aba9eed`。
