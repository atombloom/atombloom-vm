# Scratch 图形编程对接 ESP32（Wrench）——编译放哪、怎么接

## 1. 结论：Scratch 要不要带「Wrench 编译功能」？

**不必在 Scratch 本体里集成 C++ 版 Wrench 编译器。**

更稳妥的做法是：

| 位置 | 职责 |
|------|------|
| **Scratch 侧** | 积木 → 你的**中间表示**（JSON / 自定义 DSL / 直接生成 `.w` 文本） |
| **编译侧（本机离线即可）** | 中间表示 → **Wrench 源码**（可选）→ **`wr_compile` → 字节码**（无需互联网） |
| **ESP32** | 只保留 **VM**（建议 **`WRENCH_WITHOUT_COMPILER`**），接收 **字节码** 或 **预生成头文件**，执行 **`wr_run`** |

这样 ESP32 省 Flash/RAM，版本也好控：Scratch 只负责「程序长什么样」，**语义落地**和 **字节码生成**放在你控制的一条链路上。

---

## 2. 为什么一般不放在 ESP32 上编译？

- 编译器体积与 RAM 占用对 MCU 不友好；你已有 **PC 端 `wrench_dev` / 合并进工程的 `wr_compile`** 路径。
- 字节码 **端序无关**，适合 **PC 编好 → 下发**（与现有教程一致）。
- 安全与一致性：可在**本机桥接程序**里做 **语法检查、版本校验（`wr_isBytecodeValid`）、资源限额**（不依赖云）。

若坚持设备端编译：技术上可链完整 `wrench.cpp`，但通常不如「上位机编译 + 下发」划算。

---

## 3. Scratch 怎么接到这条链？（三种常见形态）

### 3.1 积木直接生成 Wrench 文本（最简单）

- 为每个积木块定义 **代码模板**（字符串拼接），输出一段 **`.w` 源码**。
- **编译**只在 **本机** 完成（离线）：例如 **随安装包自带的 `wrench` / `wrench_dev` 可执行文件**，或由 **Electron/Tauri + 内嵌 native 模块** 调用 **`wr_compile`**。
- Scratch **扩展**（浏览器里跑）通常不能自己起进程，因此常见做法是：扩展只连 **`127.0.0.1` 上的本地助手**（小 HTTP/WebSocket 服务），把 `.w` 或 JSON 发给**同一台电脑**上的进程；该进程调 CLI 或静态链接编译器，返回字节码，再经 **串口 / BLE / Wi-Fi** 发给 ESP32。**全程不需要公网或云服务**；若扩展要求「联网权限」，实际只是访问 localhost。

**Scratch 不需要内置 Wrench 编译器**，只需要 **本机助手进程 + 回环地址通信协议**（或改用 **桌面壳** 把 Scratch 与助手打成一个安装包，内部通信可改为 IPC）。

### 3.2 积木 → 中间 AST/JSON → 独立 transpiler

- Scratch 导出 **项目 JSON** 或扩展里遍历积木树，得到 **与硬件无关的 IR**。
- 用 **任意语言** 写 **IR → `.w`** 或 **IR → 直接调 `wr_compile` 的 C API**（若做成 native 工具）。

适合积木多、以后要换后端语言时只改 transpiler。

### 3.3 与现有「硬件 Scratch」生态对齐

- **mBlock / MicroBlocks / OpenBlock** 等更接近「积木 → 设备」，但协议各不同。若你锁定 **MIT Scratch 3**，离线场景下通常是 **自定义 Extension + 仅本机助手**（与上节一致）。
- 教育场景常见模式：**Scratch Link / 串口助手** 作为中间进程，负责 **编译与烧录/传输**，Scratch 只发「逻辑」。

---

## 4. 完全离线时的上位机形态（推荐）

满足「无云服务」时，任选其一或组合即可：

1. **安装包内嵌编译器**  
   发布 **Windows/macOS/Linux 安装程序**，内含 **`wrench` 可执行文件**（由本仓库 `make` 产出）及你的 **本地助手**（如 Node/Python/Go 写的小服务）。用户断网亦可编译、下发。

2. **Scratch 桌面版 + 本机助手**  
   **Scratch Desktop**（或 TurboWarp 桌面版等）与助手同机安装；扩展通过 **`http://127.0.0.1:端口`** 通信，不经过外网。

3. **单进程壳应用**  
   用 **Electron / Tauri / Qt** 内嵌 **WebView 跑 Scratch GUI**（或简化 Blockly），同进程或子进程加载 **静态链接/动态库的 `wr_compile`**，无 localhost 也可，**完全离线**。

4. **积木 → `.w` 仅生成文件**  
   扩展或壳程序只把 **`.w` 写到磁盘**，用户用现有 **串口工具 / esptool** 配合固件里的接收协议烧录；编译步骤可由 **命令行脚本**（随包提供）一键完成，同样不触网。

以上均 **不需要** 云端 API；若将来加云，可作为可选同步，与离线主线无关。

---

## 5. 推荐端到端数据流（面向 ESP32，离线）

```mermaid
flowchart LR
  subgraph scratch [Scratch 浏览器/桌面]
    B[积木编辑]
  end
  subgraph bridge [桥接：仅本机进程]
    T[积木→.w 或 IR→.w]
    C[wr_compile 或 wrench CLI]
    T --> C
    C --> BC[字节码]
  end
  subgraph esp [ESP32]
    VM[仅 VM wr_run]
    BC -->|串口/WiFi/BLE| VM
  end
  B -->|127.0.0.1 或 IPC| T
```

1. 用户在 Scratch 里搭积木并点击「下载到设备」。  
2. 扩展把程序编成 **`.w` 字符串**（或先 JSON 再在桥接层生成 `.w`）。  
3. 桥接层调用 **`wr_compile`**，得到 **`out` + `outLen`**。  
4. 通过 **你定义的帧协议**（建议带 **魔数、版本号、长度、CRC**，与 Wrench 镜像 CRC 概念一致）发给 ESP32。  
5. ESP32 **写入 SPIFFS 小段文件或驻留 RAM**，调用 **`wr_run(state, ptr, len, …)`**。

---

## 6. 你需要额外约定的「产品层」事项

- **语言子集**：只允许映射到 Wrench 的一小部分积木（避免生成 VM 不支持的语法）。  
- **宿主 API**：Scratch 里的「读传感器 / 控电机」应对应 **`wr_registerFunction`** 的固定库；积木名与 C 侧 **一一登记**。  
- **版本**：Scratch 扩展里带 **语言/字节码主版本**，ESP32 固件与**本机编译器/助手**随安装包 **同步升级**。  
- **错误反馈**：编译错误在 **本机桥接层** 用自然语言返回给 Scratch UI；运行错误用 **`wr_getLastError`** 或日志回传。

---

## 7. 与本仓库文档的关系

- 字节码生成与仅 VM 运行：见 **[tutorial-bytecode-flow-x86-esp32.md](./tutorial-bytecode-flow-x86-esp32.md)**。  
- 示例：`wrench_dev c` / `ch` 生成产物、`rb` 与 **`load_bytecode_from_file.cpp`**。

---

## 8. 用作「Scratch 积木 + 离线 VM」是否合适？

**结论（简短）**：若你的产品是 **「类 Scratch 的积木」→ 生成 **受控子集** 脚本 → 在 **ESP32 等单片机** 上跑，且能接受 **MIT Scratch 全语义（克隆、广播、列表等）不照搬**，则 **Wrench 很合适** 作为 **设备端 VM + PC 离线编译链**。若目标是 **100% 兼容 Scratch 3 运行时**，Wrench **不是** Scratch VM 替代品，工作量会集中在「用 Wrench 重写一整套 Scratch 语义」，一般不划算。

### 8.1 契合点（为什么值得选）

- **体积极小、RAM 占用低**，适合 ESP32；字节码可 **仅 VM 上设备**（`WRENCH_WITHOUT_COMPILER`）。  
- **离线闭环清晰**：本机 `wrench` 编译 → 下发字节码，无需云（见上文 §4）。  
- **外设/积木 API 自然映射**：每个硬件积木对应 **`wr_registerFunction` / `wr_registerLibraryFunction`**，和「教育机器人」类扩展一致。  
- **可控的执行模型**：**`yield`、时间片、`sys::halt`、多 `WRContext`**，便于做停止键与简单多任务（见 **[vm-pause-multiscript.md](./vm-pause-multiscript.md)**）。

### 8.2 需要接受的代价

- **不是浏览器里的 JS VM**：Scratch 网页端若要坚持「页内执行」，需 **WASM 封装** 或 **本机助手**（见 **[javascript-wasm-browser.md](./javascript-wasm-browser.md)**）。  
- **语言是 Wrench（类 C 无类型）**，不是 Scratch 块语义；你要做 **积木 → `.w` 或 IR** 的 **翻译层**，并 **刻意限制** 积木集合。  
- **Scratch 高级特性**（克隆、广播、画笔、列表的全部行为等）**不会自动存在**，需要你在宿主或代码生成里 **逐条设计**。

### 8.3 和替代方案的取舍

- **更贴近「真 Scratch」硬件方案**：往往用 **MicroBlocks / mBlock / OpenBlock** 等已有积木→固件链路；若品牌要求兼容其生态，可对比授权与协议。  
- **只要 Blockly 壳 + 自研后端**：Wrench 可作为 **后端 VM** 之一，与是否叫「Scratch」无关。

---

*概要：**Scratch 负责图形与序列化；编译放在本机（可完全离线）；ESP32 只跑 Wrench VM + 你的外设绑定。** 是否「合适」取决于你是否要完整 Scratch 语义：设备端嵌入式 + 自定义积木子集 → **合适**；完整 Scratch 兼容 → **不合适**，应换生态或自研上层。*
