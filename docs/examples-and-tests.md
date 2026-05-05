# 示例程序与测试

## 0. Opcode 对照示例（`examples/opcode_demo.w`）

Wrench 字节码由编译器生成，手写原始 opcode 字节不现实。可用 **`examples/opcode_demo.w`** 触发多类指令（字面量、全局运算、`println` 调用、`if`/`for`、浮点与字符串），再与 **`discrete_src/utils/opcode.h`** 中的 **`WROpcode`** 对照。

在**仓库根目录**执行：

```bash
bash examples/run_opcode_demo.sh
```

脚本顺序：**`wrench_dev -nostrict p`**（反汇编）→ **`c`**（生成 `/tmp/opcode_demo.wbc`）→ **`rb`**（只跑虚拟机）。需已存在 **`./wrench_dev`**（否则脚本会执行 `make dev_wrench`）。

## 1. C++ 示例（`examples/`）

### 1.1 编译命令

在仓库根目录执行：

```bash
cd examples && bash make_examples.sh
```

脚本内容等价于：

```bash
g++ -o basic   -I../src ../src/wrench.cpp basic.cpp
g++ -o multi   -I../src ../src/wrench.cpp multi_context.cpp
```

依赖 **`src/wrench.cpp`** 与 **`src/wrench.h`**（合并发行版）。若 `src/` 为空，需先在根目录执行 `make -f GNUmakefile` 生成合并源码（`wrench` 目标会调用 `wrench_dev release` 填充 `src/`）。

### 1.2 `basic`（`basic.cpp`）

- **作用**：最小集成演示——创建 `WRState`、注册宿主函数 `print`、将内嵌 Wrench 源码 `wr_compile` 为字节码、`wr_run` 执行后销毁状态。
- **脚本逻辑**：打印 `Hello World!`，再用 `for` 循环打印 `0`～`9`。
- **运行**：`./basic`。

### 1.3 `multi`（`multi_context.cpp`）

- **作用**：演示 **同一 `WRState` 下多个独立上下文** 与 **`yield` 协作式调度**。
- **`EventHandler`**：对每段 Wrench 代码 `wr_compile` → `wr_run` 得到 `WRContext`，再用 `wr_getFunction` 取脚本中的 `handler`；`callFunction` 里循环 `wr_callFunction`，若协程挂起则通过 **`wr_getYieldInfo`** 读取 yield 参数，写回返回值后继续执行。
- **`wr_getYieldInfo` 参数顺序**（与 `wrench.h` 一致）：  
  `(context, WRValue** args, int* argnum, WRValue** returnValue)`  
  即依次为 **参数区首指针**、**参数个数**、**用于写回 resume 结果的 `WRValue*` 的存放位置**。旧示例若写成 `(context, &argnum, &firstArg, &returnValue)` 会与当前 API 不匹配，无法通过编译。
- **运行**：`./multi`；输出包含三个 handler 的进入信息、带 `yield` 的 event 1 与宿主对每次 yield 的 `+1` 回传，以及对 event 2/3 的多次调用顺序。

## 2. 回归测试（`make test`）

### 2.1 命令与产物

在仓库根目录：

```bash
make -f GNUmakefile test
```

流程概要：

1. 将 `discrete_src/` 下各模块编译为 `objs_linux/*.o`。
2. 链接生成 **`test_wrench_cross_module_globals`**（Doctest，跨模块全局与调用隔离）。
3. 链接生成 **`wrench_dev`**，并执行 **`./wrench_dev t`**：按 **`test_files.txt`** 顺序加载 `tests/*.c`（实为 Wrench 源码 + 顶部 `/*~ ... ~*/` 期望输出），编译运行后与期望文本比对。

### 2.2 `test_files.txt`

列出参与回归的文件路径；首行 `tests/000_` 等为占位或空文件时由运行器跳过逻辑以运行器实现为准。每条用例文件内：

- **`/*~` 与 `~*/`** 之间为 **期望的标准输出**（供与 `println`/`print` 捕获结果比对）。

### 2.3 编译器标志与测试脚本

`test_files.txt` 中的历史脚本普遍使用 **不显式写 `var` 即可对全局赋值** 的写法。这与命令行 **`wrench -nostrict`** 一致，对应 API 中的 **`WR_NON_STRICT_VAR`**。  
`runTests` 内对 `wr_compile` 应传入 **`WR_INCLUDE_GLOBALS | WR_NON_STRICT_VAR`**，否则会出现类似 `001_operations.c` 第 67 行 `y = "BB"` 的编译错误，若未检查返回值又继续执行，还可能表现为 **`WR_ERR_bad_bytecode_CRC`** 等二次错误。

（当前仓库已在 `discrete_src/utils/wrench_cli.cpp` 的 `runTests` 中按上述方式传入标志，以便 `make test` 全量通过。）

### 2.4 其它内嵌测试

`wrench_dev t` 末尾还会运行若干 C++ 内嵌用例（如「未限定枚举成员名应编译失败」「`blank` 变量禁止初始化」等），其中 **故意失败** 的编译错误日志会带有说明性标题，**不代表回归失败**。

## 3. 与合并源码 `src/` 的关系

- **日常开发与跑测试**：以 **`discrete_src/` + `GNUmakefile`** 为准，`wrench_cli.cpp` 的修改在 **`make wrench`** 发布合并进 `src/wrench.cpp` 后才会进入单文件发行树。
- **仅编译 `examples/make_examples.sh`**：只需 **`src/wrench.cpp` / `src/wrench.h`** 存在且与当前语言/ API 一致即可。
