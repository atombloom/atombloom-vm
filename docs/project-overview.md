# Wrench 项目总览

## 1. 项目定位

**Wrench** 是一套面向 **极低 RAM 与程序体积** 场景的脚本方案：包含 **优化型编译器** 与 **高性能虚拟机**，主打在 Arduino 等资源受限设备上运行。官方 README 给出的量级参考为：虚拟机编译产物约 **28KB**（Arduino 场景）、运行时约 **低于 700 字节 RAM** 即可在 Uno Mini 等板子上完整工作。

当前版本号见根目录 `version.txt` 与 `src/wrench.h` 中的 `WRENCH_VERSION_*` 宏（与 `CHANGELIST` 一致维护）。

## 2. 核心特性摘要

- **弱类型语言**：原生支持 32 位整数、浮点、字符串；语法接近 **去掉类型名的 C**。
- **字节码**：端序无关、体积小；可从 **ROM 直接执行**，无需在 RAM 中再复制一份完整代码镜像。
- **多上下文**：同一 `WRState` 下可并发/协作式运行多个 `WRContext`（协程、yield 等能力在测试与变更日志中有体现）。
- **原生互操作**：脚本与 C/C++ 双向调用，回调开销设计得较小。
- **垃圾回收**：主要针对 **动态数组** 等分配；若业务不频繁分配/释放数组，GC 基本不触发。
- **标准控制流**：`if` / `for` / `while` / `do` / `switch` / 函数等；**真正的 switch**（非简单 if-else 糖）。
- **结构体**：支持 struct，且静态数据可被宿主直接读写。
- **命令行工具**：`GNUmakefile` 构建出 `wrench` / `wrench_dev`，用于编译脚本、发布合并源码等。

## 3. 仓库目录结构

| 路径 | 作用 |
|------|------|
| `src/wrench.h`、`src/wrench.cpp` | **单文件发行形态**：将 `discrete_src` 中离散源码 **合并** 后的产物；集成时通常只包含这两个文件即可（`#define WRENCH_COMBINED`）。 |
| `discrete_src/` | **模块化源码**：编译器 `cc/`、虚拟机 `vm/`、标准库 `lib/`、调试 `debug/`、工具 `utils/` 等，便于开发与按功能裁剪。 |
| `GNUmakefile`、`Makefile` | Linux 等环境下的主构建入口；默认 `g++`，C++ 标准为 `c++98`（可按需改为 c++11/17）。 |
| `tests/` | 回归与单元测试用 C 源码（由 CLI 驱动执行）。 |
| `examples/` | C++ 集成示例、`*.w` 示例脚本、Arduino 工程及 `make_examples.sh`。 |
| `www/` | Web 端演示与性能对比相关静态资源（脚本、样式、多种语言基准）。 |
| `win32/` | Visual Studio 工程文件。 |
| `README` | 上游快速入门、Hello World 示例与 `g++` 编译命令。 |
| `CHANGELIST` | 版本变更记录。 |

## 4. 构建与产物

- **完整开发构建**：在仓库根目录执行 `make`（或 `make -f GNUmakefile`），生成对象文件于 `objs_linux/`，最终链接出 **`wrench`**。
- **发布合并源码**：`GNUmakefile` 中 `wrench` 目标会调用 `wrench_dev release discrete_src src/.`，将离散源码 **打包** 进 `src/wrench.cpp` / `src/wrench.h`，再编译精简 CLI。
- **测试**：`make test` 会构建 `test_wrench_cross_module_globals` 与 `wrench_dev` 并运行测试套件（`wrench_dev t`）。

默认编译宏示例（见 `GNUmakefile`）：`-DWRENCH_LINUX_FILE_IO`；串口/TCP/调试等能力通过 `wrench.h` 中的宏选择性开启。

## 5. 集成方式（宿主程序）

典型流程（与根目录 `README` 一致）：

1. 将 **`src/wrench.h`** 与 **`src/wrench.cpp`** 加入工程并编译链接。
2. `wr_newState()` 创建状态；`wr_registerFunction()` 注册原生函数。
3. `wr_compile()` 将 Wrench 源码编译为字节码；成功后 `wr_run()` 加载并执行。
4. `wr_destroyState()` 释放状态；编译得到的字节码缓冲区需按文档使用 `wr_free` / `free` 策略释放（以头文件约定为准）。

头文件中还提供：全局引用 `wr_getGlobalRef`、字节码校验 `wr_isBytecodeValid`、反汇编 `wr_disassemble`、可选 **时间片** `WRENCH_TIME_SLICES`、栈大小 `WRENCH_DEFAULT_STACK_SIZE`、紧凑模式 `WRENCH_COMPACT` / `WRENCH_REALLY_COMPACT`、嵌入式场景 **无编译器** `WRENCH_WITHOUT_COMPILER` 等。

## 6. 语言与运行时要点（实现向）

- **编译器**：词法/语法在 `discrete_src/cc/`（如 `token.cpp`、`expression.cpp`、`cc.cpp`、`link.cpp`、`optimizer.cpp`）。
- **虚拟机**：核心在 `discrete_src/vm/`（`vm.cpp`、`operations*.cpp`、`gc*.cpp`、`scheduler.cpp`、`index.cpp`）。
- **标准库**：`discrete_src/lib/std*.cpp` 等，覆盖字符串、数学、容器、序列化、IO、TCP 等；与平台相关的 IO 实现在 `std_io_*.cpp` 系列中择一链接。
- **调试**：`discrete_src/debug/` 提供反汇编、服务端/客户端调试、串口与 TCP 通信等（需 `WRENCH_INCLUDE_DEBUG_CODE` 等宏配合）。

## 7. 嵌入式（Arduino）

`examples/arduino/` 下提供 `hello_world` 与 `debug` 示例 INO 工程，内含对应 `wrench.cpp` / `wrench.h`，展示在 MCU 上的最小集成路径。

## 8. 许可

MIT License，版权信息见 `src/wrench.h` 文件头与 `license.txt`。

---

*本文档由仓库结构、`README`、`GNUmakefile`、`CHANGELIST` 与公开头文件整理而成；具体 API 行为以 `src/wrench.h` 内注释为准。*
