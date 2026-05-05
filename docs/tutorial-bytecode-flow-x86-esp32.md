# 从「指令集」到在 x86 上跑通，再到 ESP32：流程教程（基于 Wrench）

你关心的链路可以概括成四步：**语言 / 指令集 → 编译成字节码 → 宿主程序持有字节码 → 虚拟机解释执行**。下面先讲通用思路，再落到 **Wrench** 上在 x86 走通全流程，最后说明迁到 **ESP32** 时通常怎么切。

---

## 1. 通用模型（自己造虚拟机时也会这么分层）

| 阶段 | 做什么 | 典型产物 |
|------|--------|-----------|
| **指令集（ISA）设计** | 定好「虚拟机认识的原子操作」：算术、跳转、读写局部/全局、调用、返回等 | 枚举 opcode + 每条指令的编码格式（固定长或变长） |
| **编译器** | 把高级语言或 IR 翻译成字节序列 | `.bc`、`.wrench` 等二进制或 `unsigned char[]` |
| **宿主程序** | 读文件或链接进只读段，得到「字节码缓冲区指针 + 长度」 | `mmap` / `fread` / `extern const uint8_t script_bc[]` |
| **虚拟机** | 取指 → 译码 → 执行，维护 PC、栈、调用帧 | `wr_run(state, ptr, len)` 一类入口 |

**在 Wrench 里**：指令集与编码已由实现定义（见 `discrete_src/utils/opcode.h` 中的 `WROpcode`），你一般 **不需要从零设计 ISA**，而是 **理解已有字节码 + 编译选项 + 宿主如何喂给 VM**。

```mermaid
flowchart LR
  subgraph host_pc [x86 主机]
    A[".w 源码"] --> B["编译器 wr_compile"]
    B --> C["字节码缓冲区"]
    C --> D["wr_run VM"]
  end
  subgraph esp32 [ESP32 设备]
    C2["预置字节码\n(数组或 SPIFFS)"] --> D2["同 VM\n(常去掉编译器)"]
  end
  B -.->|"生成产物拷贝到设备"| C2
```

---

## 2. 在 x86（Linux）上用 Wrench 走通全流程

### 2.1 准备工具链

在仓库根目录构建带编译器的 CLI（开发用 **`wrench_dev`** 即可）：

```bash
make -f GNUmakefile dev_wrench
```

得到 `./wrench_dev`。发布合并的 `./wrench` 同理，只要构建里 **未** 定义 `WRENCH_WITHOUT_COMPILER`。

### 2.2 写脚本 → 编译成原始字节码文件

新建 `hello.w`（示例）：

```javascript
println("hello from bytecode file");
```

**编译为二进制字节码**（命令：`c 输入 输出`）：

```bash
./wrench_dev c hello.w hello.wbc
```

若脚本里大量隐式全局（不写 `var`），与测试套件一致，可加上 **`-nostrict`**：

```bash
./wrench_dev -nostrict c hello.w hello.wbc
```

### 2.3 仅加载字节码运行（模拟「设备上没有编译器」）

```bash
./wrench_dev rb hello.wbc
```

这里 **`rb`** = run bytecode：内部 **`fopen` → `wr_run`**，不经过 `wr_compile`。这就是你在 ESP32 上最终希望接近的路径：**设备只保留 VM + 字节码**。

### 2.4 一条命令：源码直接解释运行（开发时常用）

```bash
./wrench_dev r hello.w
```

等价于 **读源文件 → `wr_compile` → `wr_run`**，适合在 PC 上改脚本快速验证，**不等于** 嵌入式最终形态。

### 2.5 查看「指令集」长什么样：反汇编

- 对 **源文件** 编译后打印反汇编：

  ```bash
  ./wrench_dev p hello.w
  ```

- 对 **字节码文件** 反汇编：

  ```bash
  ./wrench_dev d hello.wbc
  ```

底层是 **`wr_disassemble`**。opcode 名字与枚举对应关系在 **`discrete_src/utils/opcode.h`**（`WROpcode`）。

### 2.6 把字节码嵌进 C/C++ 头文件（方便烧录进 Flash）

```bash
./wrench_dev ch hello.w hello_bc.h myscript
```

会生成可 `#include` 的头文件，其中典型符号为 **`myscript_bytecode`**、**`myscript_bytecodeSize`**（以 CLI 帮助为准）。宿主里：

```cpp
#include "hello_bc.h"
// ...
wr_run(state, (const unsigned char*)myscript_bytecode, myscript_bytecodeSize, true);
```

---

## 3. 「自己写宿主程序」：编译 → 加载 → 运行

你要的流程是：**写一个 C++ 程序 → 用 g++ 编译 → 程序里 `wr_run` 加载字节码**。

仓库里已有最小源内嵌示例：`examples/basic.cpp`。与「从文件加载」的差别只在于字节码来源是 **`fread`** 还是字符串/头文件里的数组。

完整可编译示例见：**`examples/load_bytecode_from_file.cpp`**（从命令行传入 `.wbc` 路径，读入后 `wr_run`）。编译示例（在 `examples/` 目录）：

```bash
g++ -o load_bc -I../src ../src/wrench.cpp load_bytecode_from_file.cpp
./load_bc hello.wbc
```

（需先用 `wrench_dev c` 生成 `hello.wbc`。）

---

## 4. 迁到 ESP32 时的推荐流程（仍在 x86 上先做对的那些事）

1. **在 PC 上固定语言子集与编译选项**  
   决定要不要 `-nostrict`、要不要 `WR_INCLUDE_GLOBALS`、是否嵌入调试信息（一般嵌入式关）。

2. **在 PC 上生成最终字节码**  
   使用 `wrench c` / `wrench ch`，把 **`.wbc` 或头文件** 当作「只读资源」纳入 ESP-IDF / Arduino 工程。

3. **设备端构建**  
   - 使用 **`src/wrench.cpp` + `src/wrench.h`** 或 `discrete_src` 按需裁剪。  
   - 强烈建议定义 **`WRENCH_WITHOUT_COMPILER`**：减小体积，避免在 MCU 上跑编译器。  
   - 根据官方头文件注释选择 **`WRENCH_SPIFFS_FILE_IO`** / **`WRENCH_LITTLEFS_FILE_IO`** 等，并链接对应 `std_io_*.cpp`。

4. **执行字节码**  
   与 x86 相同：**指针 + 长度** 交给 **`wr_run`**；字节码可放在 **PROGMEM / Flash 映射常量区**，只要 CPU 支持从该地址取指（Wrench 支持从 ROM 执行，见项目 README）。

5. **栈与 RAM**  
   用 **`wr_newState(栈深度)`** 按实际递归深度调小；注意 `WRENCH_DEFAULT_STACK_SIZE` 等宏。

6. **字节序**  
   Wrench 字节码 **端序无关**；在 PC 编译、在 ESP32 运行是官方支持场景，但 **同一主版本** 的 VM 与生成字节码应匹配（见 **`wr_isBytecodeValid`**）。

---

## 5. 若你想「从零练手」最小玩具 VM（与 Wrench 无关）

教学上可以按顺序做：**10 条以内 opcode**（push 常数、add、jmp、jz、print）→ **手写栈机解释循环** → **写一个简单的递归下降或栈计算器编译到字节数组** → **宿主只 fread 数组并交给 `run()`**。  
工程上若目标是 ESP32 上跑脚本，**直接沿用 Wrench 的 ISA + 编译器** 通常比自研 ISA 更省时间。

---

## 6. 相关仓库路径速查

| 用途 | 路径 |
|------|------|
| Opcode / 指令枚举 | `discrete_src/utils/opcode.h` |
| CLI：c / ch / r / rb / p / d | `discrete_src/utils/wrench_cli.cpp` |
| 公开 C API | `src/wrench.h` |
| Arduino 集成参考 | `examples/arduino/hello_world/` |

更细的测试与示例说明见 **[示例与测试](./examples-and-tests.md)**。
