# Wrench 项目文档索引

本目录包含对 **Wrench** 嵌入式脚本语言（编译器 + 虚拟机）的仓库级说明，便于快速上手与二次开发。

| 文档 | 说明 |
|------|------|
| [项目总览](./project-overview.md) | 定位、特性、目录结构、构建与集成要点 |
| [示例与测试](./examples-and-tests.md) | `examples/`、`opcode_demo` 反汇编对照 `opcode.h`、`make test`、`wr_getYieldInfo` 等 |
| [字节码流程教程（x86 → ESP32）](./tutorial-bytecode-flow-x86-esp32.md) | ISA/编译/加载/运行全流程；CLI 与 `load_bc` 示例 |
| [Scratch 对接 ESP32](./scratch-esp32-integration.md) | 编译放 PC/云还是设备；积木→字节码→下发的推荐架构 |
| [JS / 浏览器](./javascript-wasm-browser.md) | 无官方 JS 版；WASM（Emscripten）依赖/宏评估与分阶段实施步骤 |
| [扩展宿主 API](./extending-host-api.md) | 外设/自定义调用：`wr_registerFunction`、库函数；非扩展 opcode；编译器更新含义 |
| [VM 暂停与多脚本](./vm-pause-multiscript.md) | `yield`、时间片、`sys::halt`、多 `WRContext`、`WrenchScheduler` |

上游演示与更多资料见仓库根目录 `README` 中的链接：<https://home.workshopfriends.com/wrench/www>。
