# JavaScript 版编译器？能否在浏览器里跑？

## 1. 本仓库有没有「官方 JS 版」？

**没有。** Wrench 的**编译器与虚拟机**均为 **C++**（`discrete_src/`、`src/wrench.cpp`）。不存在维护中的 **纯 JavaScript/TypeScript** 移植版。

`www/` 目录是 **HTML/CSS/说明性页面**，不是把 Wrench 编译器用 JS 重写后的实现。

---

## 2. 能用 JS「实现一遍」吗？

- **理论上可以**：把词法/语法/代码生成和 VM 按 `opcode.h` 与现有语义用 JS/TS 重写，工作量很大，且需与主版本 **字节码与行为** 长期对齐。
- **工程上更现实的做法**：**不把编译器用 JS 重写**，而是把 **现有 C++ 用 Emscripten 等工具编译成 WebAssembly**，在浏览器里用 **JS 调 WASM** 导出函数（如包装 `wr_compile` / `wr_run`）。这样仍是「在浏览器里跑」，但核心不是手写 JS 虚拟机。

---

## 3. 「在浏览器直接运行」的几种含义

| 方式 | 说明 |
|------|------|
| **纯 JS，无 WASM** | 本仓库**不提供**；需自研全端口或第三方若存在需自行评估兼容性。 |
| **WASM（推荐若要坚持浏览器内编译）** | 将离散 `discrete_src/*.cpp`（或合并后的 `src/wrench.cpp`）编为 **`.wasm` + JS glue**，页面里 `compile(source) -> Uint8Array`，再 `run(bytecode)`。体积与构建链（Emscripten）需你维护。 |
| **浏览器只当编辑器，编译在本地** | Scratch 扩展连 **127.0.0.1 助手**（见 [scratch-esp32-integration.md](./scratch-esp32-integration.md)），助手仍是 **原生 `wrench` 可执行文件**；**不要求**浏览器内嵌编译器。 |

---

## 4. 和 Scratch / 离线的关系

若必须 **纯前端、无本地助手**：要么上 **WASM 版 Wrench**（自研构建），要么接受 **仅把积木生成 `.w` 文本** 由用户下载，再在离线环境用桌面 `wrench c` 编译——浏览器本身不执行编译。

---

## 5. 本仓库用 Emscripten「干净编译」：依赖与宏（评估结论）

根目录 **`Makefile`** 用 **`-std=c++98`**、`-iquote discrete_src -I.`，把 `discrete_src` 下多份 `.cpp` 编成目标文件列表（见 `Makefile` 中 `OBJS`）。**WASM 构建建议沿用同一套离散源文件列表**，不必依赖「`wrench_dev release` 合并出的 `src/wrench.cpp`」路径。

### 5.1 与系统 / POSIX 相关的宏

| 宏 | 本仓库典型情况 | WASM 集成时注意 |
|----|----------------|------------------|
| **`WRENCH_LINUX_FILE_IO`** | 当前 `Makefile` 的 `FLAGS` 常打开 | `std_io.cpp` 使用 `stat` / `open` / `fcntl` / `unistd` / `fopen` 等。Emscripten 提供 **虚拟文件系统**（如 MEMFS），**不是**用户本机任意路径。若网页不需要脚本 `io::readFile` 等，可**不定义**此宏：此时 `wr_loadIOLib` 为空实现，减少 POSIX 表面积。 |
| **`WRENCH_LINUX_TCP` / `WRENCH_WIN32_TCP`** | 默认 `Makefile` **未**打开 | `std_tcp.cpp` 中 socket 代码仅在上述宏开启时编译；否则 **`wr_loadTCPLib` 为空函数**，不会拉入 Berkeley socket。浏览器 WASM 保持不打开即可。 |
| **`WRENCH_INCLUDE_DEBUG_CODE` + 串口/TCP** | `wrench.h` 默认注释掉 | 调试通信相关 `.cpp` 基本不参与实质编译。 |
| **`WRENCH_LINUX_SERIAL`** | 通常未打开 | `linux_comm.cpp` 在宏关闭时接近空翻译单元。 |
| **`WRENCH_ARDUINO_FASTLED`** | 未打开 | `fastled_lib.cpp` 不编译 Arduino/FastLED 主体。 |

### 5.2 标准库与时间

- **`wr_loadAllLibs`**（`discrete_src/lib/std.cpp`）会调用 `wr_loadTCPLib`：在 **未**定义 TCP 宏时该函数**为空**，无额外链接依赖。
- **`std::time`**：`wr_std_time` 的条件编译包含 `defined(__clang__)`，Emscripten（Clang）一般会启用 **`time(0)`** 路径。
- **`time::ms`（`wr_milliseconds`）**：仅在 `#ifdef _WIN32` 与 `#ifdef __linux__` 下写入返回值。务必在目标工具链上执行 `emcc -dM -E -x c /dev/null | grep -E 'linux|EMSCRIPTEN'` 等检查；若 **`__linux__` 未定义** 且非 Windows，可能出现返回值未初始化。稳妥做法：为 **`__EMSCRIPTEN__`** 增加单独分支（例如调用 `emscripten_get_now()` 或经确认的 `gettimeofday` 封装）。

### 5.3 宿主 API（与 C++ 能否编过无关，与产品能力有关）

脚本通过 **`wr_registerFunction` / `wr_registerLibraryFunction`** 调用原生逻辑（见 [extending-host-api.md](./extending-host-api.md)）。在 WASM 中需用 **`EM_JS` / `EM_ASM`** 或 Emscripten 的 **JS 函数指针（`addFunction` 等）** 把回调接到浏览器；这是**集成工作**，不是编译器是否支持的问题。

### 5.4 不建议链进「网页用 WASM」主目标的文件

- **`discrete_src/utils/wrench_cli.cpp`**：面向本机 CLI、测试列表、`fopen` 等，不适合作为浏览器入口。应单独编写 **薄封装**（见下文「实施步骤」）。
- 若追求体积，可在确认无引用后从链接列表中剔除调试相关 `.o`（在关闭 `WRENCH_INCLUDE_DEBUG_CODE` 的前提下）。

---

## 6. 实施步骤（可照着做）

### 6.1 环境与仓库准备

实操汇总（环境、`make` 命令、产物说明、浏览器部署物）另见 **[docs_ems/README.md](../docs_ems/README.md)**。

1. 安装 **Emscripten**（官方 [emsdk](https://github.com/emscripten-core/emsdk)），保证 `emcc` / `em++` 在 `PATH`（安装后需在 shell 中 `source emsdk_env.sh` 或等价步骤）。
2. 在本仓库**根目录**工作；头文件与 `g++` 一致：**`-iquote discrete_src -I.`**（已写入仓库内的 **`GNUmakefile.wasm`**）。
3. 选定宏：首版建议 **`WRENCH_LINUX_FILE_IO` 关闭**（纯内存编译运行），待需要 `io::*` 再打开并接受虚拟 FS 配置。

**仓库内一键核对与编译（默认生成 `build_wasm/wrench.js` + `build_wasm/wrench.wasm`；仅目标文件用 `make -f GNUmakefile.wasm objs`）：**

```bash
make -f GNUmakefile.wasm check-emcc   # 确认 em++ 可用
make -f GNUmakefile.wasm
```

说明：薄封装源 **`discrete_src/wasm/wrench_wasm_bindings.cpp`** 与链接选项已写入 **`GNUmakefile.wasm`**；产物与导出符号汇总见 **[docs_ems/编译到EMS_README.md](../docs_ems/编译到EMS_README.md)**。浏览器内试编译、下载字节码或写入本机 **`wrench_server/saved_bytecode/`** 见 **[wrench_server/README.md](../wrench_server/README.md)**。

若需与桌面版一致打开 Linux 文件 IO，可临时覆盖编译选项（自行承担 Emscripten 虚拟 FS 语义），例如：

`make -f GNUmakefile.wasm WASM_FLAGS='-O2 -iquote discrete_src -I. -std=c++98 -MD -DWRENCH_LINUX_FILE_IO' objs`

### 6.2 编译产物形态

- 输出 **`wrench.js` + `wrench.wasm`**（或单文件 `-sSINGLE_FILE`，体积更大）。
- 使用 **`-sALLOW_MEMORY_GROWTH=1`**（或预留足够 `INITIAL_MEMORY`），避免 `wr_compile` 大脚本 OOM。
- 导出符号：链接选项如 **`-sEXPORTED_FUNCTIONS=_malloc,_free,...`**（函数名前缀下划线依工具链版本为准），并对需从 JS 直接调用的 C 接口使用 **`extern "C"`** 与 **`EMSCRIPTEN_KEEPALIVE`**。

### 6.3 新增薄封装源文件（推荐）

在仓库中新增例如 **`discrete_src/wasm/wrench_wasm_bindings.cpp`**（路径自定），职责仅包括：

- `extern "C"` 包装 **`wr_newState` / `wr_destroyState`**、**`wr_loadAllLibs` 或按需子集**（见 `wrench.h` 中 `wr_loadMathLib` 等）、**`wr_compile` / `wr_run` / `wr_free`**、以及按需 **`wr_destroyContext`** 等。
- 从 JS 传入的 **源码指针 + 长度**：写入 Module 堆（`malloc` + `stringToUTF8` 或手动拷 `HEAPU8`），调用 `wr_compile`，再把 **`out` / `outLen` 拷到 JS 可见的 buffer，并 `wr_free` 编译器分配的缓冲**（遵循头文件关于所有权的说明）。
- 避免在封装层依赖 `argc`/`argv` 或磁盘路径。

（具体符号名以 **`discrete_src/wrench.h`** 为准；若与合并版 `src/wrench.h` 有差异，以你实际参与链接的头文件为准。）

### 6.4 与根 `Makefile` 对齐的离散编译

用 `em++` 替换 `g++`，**逐文件**编译与 `Makefile` `OBJS` 相同的 `.cpp` 列表生成 `.o`，再与 **`wrench_wasm_bindings.cpp`** 一同链接。示例（**仅作结构示意**，路径与宏请按项目调整）：

```bash
# 示例：单文件编译（重复对每个 OBJ 源文件执行）
em++ -std=c++98 -O2 \
  -iquote discrete_src -I. \
  -c discrete_src/cc/cc.cpp -o build/cc.o

# 链接（示意：列出所有 build/*.o + bindings）
em++ -O2 build/*.o discrete_src/wasm/wrench_wasm_bindings.cpp \
  -o wrench.js \
  -sALLOW_MEMORY_GROWTH=1 \
  -sEXPORTED_RUNTIME_METHODS='["ccall","cwrap","UTF8ToString","stringToUTF8","lengthBytesUTF8","getValue","setValue","HEAPU8"]' \
  -sMODULARIZE=1 -sEXPORT_NAME=createWrenchModule
```

实际 **`EXPORTED_FUNCTIONS`** 需包含 `_malloc`、`_free` 以及你导出的 `wr_*` 包装函数名；若使用 **`cwrap`** 调用 C 导出函数，需保证这些符号未被剔除。

### 6.5 浏览器 / 前端侧（最小流程）

**部署方式、MIME/CORS、`locateFile`、本地静态服务与完整 HTML 示例**见 **[docs_ems/编译到EMS_README.md](../docs_ems/编译到EMS_README.md)** §4–§5。

1. 加载胶水脚本，调用 **`createWrenchModule()`**（若使用 `MODULARIZE`）得到 `Module`。
2. 在 **`Module.onRuntimeInitialized`** 后调用封装好的 **`compileUtf8(sourceString) -> Uint8Array`**（内部：`malloc` → 写内存 → `wr_compile` → 拷出 → `free`）。
3. **`runBytecode(bytes)`**：`malloc` → 写入字节码 → `wr_run` → 按 API 处理返回的 **`WRContext*`** 与错误状态（见 [examples-and-tests.md](./examples-and-tests.md) 关于错误与 flag 的说明）。
4. 宿主能力：在 C++ 侧注册回调，回调内使用 **`EM_JS`** 调用 DOM / Web API；或由 JS 注册函数指针进 WASM（查阅当前 Emscripten 文档中 **`addFunction` / wasm 表增长** 选项）。

### 6.6 静态与质量检查

- 用桌面 **`wrench` / `wrench_dev`** 对同一段 `.w` 做对照：**字节码 CRC / `wr_isBytecodeValid`**（若使用）应与 WASM 路径一致。
- 关注 **首包体积**：可尝试 **`-Oz`**、**闭包压缩**、以及仅链接所需 `.o`；若设备端仅需 VM，另做 **`WRENCH_WITHOUT_COMPILER`** 的 WASM 分包（与 ESP32 仅 VM 思路一致，见 [scratch-esp32-integration.md](./scratch-esp32-integration.md)）。

---

## 7. 开展路线（分阶段推进）

| 阶段 | 目标 | 产出 |
|------|------|------|
| **MVP** | 证明链路与语义 | 离散源 + `wasm` 绑定；JS 可调通 `compile` → `Uint8Array`、`run` 跑通 `examples/basic.cpp` 同类脚本；宏尽量关闭 FILE_IO/TCP。 |
| **功能对齐** | 接近桌面行为 | 按需打开 `WRENCH_LINUX_FILE_IO` 并配置 MEMFS；修复/验证 **`time::ms`** 在 `__EMSCRIPTEN__` 下的实现；补 **错误信息** 与 `WR_INCLUDE_GLOBALS` 等 flag 与文档一致。 |
| **产品化** | Scratch / 教学场景 | 按积木约定实现 **宿主注册表**（`wr_registerFunction` 等）；可选 **Worker** 中跑 WASM，避免阻塞 UI；按需拆分「仅 VM」wasm 减小下载。 |

---

*概要：**无官方 JS 实现；浏览器内编译的推荐路线是用 Emscripten 封装本仓库 C++。离散编译与根 `Makefile` 的 `OBJS` 对齐；慎选 `WRENCH_*` 宏；用独立绑定源替代 `wrench_cli.cpp`；注意 `time::ms` 与内存/导出配置。***
