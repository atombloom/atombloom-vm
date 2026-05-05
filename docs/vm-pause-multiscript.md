# VM 能否暂停/退出？能否多脚本？如何改造

## 1. 中途暂停（协作式 / 时间片）

### 1.1 脚本内 `yield`（协作式暂停）

脚本可调用 **`yield(...)`**，虚拟机把当前位置记下来并**返回**到宿主；宿主用 **`wr_getYieldInfo`** 读参数，再用 **`wr_continue`** 恢复。  
示例见仓库 **`examples/multi_context.cpp`**，与 **`wr_callFunction`** 配合可做「跑一段 → 处理外设 → 再跑」。

这不是抢占式暂停，而是**显式让出**。

### 1.2 时间片（近似「每步可被打断」）

在编译选项中定义 **`WRENCH_TIME_SLICES`** 后，可用：

- **`wr_setInstructionsPerSlice(w, n)`**：每次进入解释器最多执行 **n 条指令**，然后**强制 yield**（与脚本 `yield` 不同，属 VM 强制的协作点）。
- **`wr_forceYield(w)`**：尽快让当前执行进入 yield 语义。
- **`wr_slicesUsedLastCall(w)`**：统计上次实际跑了多少条。

头文件说明见 **`src/wrench.h`** 中 `WRENCH_TIME_SLICES` 一段。

启用后还提供 **`WrenchScheduler`**（同头文件）：**`addThread` / `tick` / `removeTask`**，在 **多个 `WRContext`** 之间按时间片轮转（见 **`discrete_src/vm/scheduler.cpp`**）。适合「多脚本各跑一小段」的调度壳。

**代价**：每条指令多一次计数/判断，体积与速度略受影响（头文件注释已说明）。

---

## 2. 退出 / 中止执行

### 2.1 正常结束

脚本执行到 **`Stop` / `Return`** 等路径，**`wr_callFunction` / `wr_run`** 返回非空返回值或上下文进入可销毁状态（视调用方式而定）。

### 2.2 脚本请求中止：`sys::halt`

加载 **`sys` 库**（如 **`wr_loadSysLib`** 或 **`wr_loadAllLibs`**）后，脚本可调用：

```javascript
sys::halt( 错误码整数 );
```

实现见 **`discrete_src/lib/std_sys.cpp`** 的 **`wr_halt`**：设置 **`w->err`**；解释器在 **`CallLibFunction`** 返回后会 **`if ( w->err ) return 0`**，从而**结束本次执行**（见 **`discrete_src/vm/vm.cpp`** 中 `CallLibFunction` 分支）。  
错误码需在 **`WR_USER`～`WR_ERR_LAST`** 约定范围内（见注释与测试 **`testHalt`**）。

### 2.3 宿主侧「强行停」

- **安全做法**：在 **`WRENCH_TIME_SLICES`** 打开的前提下，用时间片把执行切成短段；在宿主循环里**不再** `wr_continue` / `wr_callFunction`，并 **`wr_destroyContext`** 销毁对应上下文。  
- **运行中任意时刻 `wr_destroyContext`**：可能与不稳定的栈/PC 状态冲突，**不推荐**在无文档保证的情况下对「正在解释中的」上下文硬杀；优先 **halt + 检查 `wr_getLastError`**，或只在 **yield 点** 销毁。

---

## 3. 多脚本 / 多任务

### 3.1 已支持：同一 `WRState` 下多个 `WRContext`

- **`wr_newContext(w, bytecode, len, takeOwnership)`**：再挂一块字节码。  
- **`wr_run(...)`**：返回 **`WRContext*`** 时可保留，之后 **`wr_callFunction`** 调不同函数。  
- **`wr_import(parentCtx, bytecode, len, ...)`**：把另一段字节码挂成**子模块/导入上下文**（与主脚本隔离全局，见测试 **`test_wrench_cross_module_globals.cpp`**）。

因此「多脚本」可以是：**多份字节码 → 多个 context**，或 **一份字节码里多入口函数**，由宿主决定调度顺序。

### 3.2 已支持：`WrenchScheduler`（需 `WRENCH_TIME_SLICES`）

**`addThread`** 为每段字节码起一个可 yield 的任务，**`tick`** 里对每个未完成 context 调用 **`wr_callFunction`**，**`removeTask`** 可摘掉某个任务。适合嵌入式里**主循环**里周期性 `scheduler.tick()`。

### 3.3 不支持、需自研的部分

- **真正抢占式多线程**：同一 `WRContext` 被两个 RTOS 任务同时 `wr_callFunction` **不安全**；应 **一 context 一线程式串行访问**，或用锁包住 VM 调用。  
- **无时间片时的「任意指令级暂停」**：只能靠 **`yield`** 或打开 **`WRENCH_TIME_SLICES`**。

---

## 4. 改造建议速查

| 需求 | 做法 |
|------|------|
| Scratch「停止」积木 | 宿主不再 `continue`；或注入 **`sys::halt`**；或 `removeTask` / `wr_destroyContext`（仅在安全点）。 |
| 多用户程序排队跑 | 每程序一个 **`WRContext`**，顺序或 **`WrenchScheduler.tick`** 轮转。 |
| 与 RTOS 集成 | 单任务独占 VM；或时间片 + 在 **`tick` 里喂狗 / 读传感器**。 |
| 更细粒度断点 | **`WRENCH_INCLUDE_DEBUG_CODE`** 与调试协议（`discrete_src/debug/`），工作量大，偏工具链。 |

---

## 5. 相关文件

- 时间片与调度：`discrete_src/vm/scheduler.cpp`，**`src/wrench.h`**（`WRENCH_TIME_SLICES`、`WrenchScheduler`）。  
- `sys::halt`：**`discrete_src/lib/std_sys.cpp`**。  
- 多上下文示例：**`examples/multi_context.cpp`**。

---

*概要：**支持协作式 `yield`、可选指令时间片与调度器、脚本 `sys::halt` 中止；多脚本用多 `WRContext` / `wr_import` / `WrenchScheduler`。硬暂停需时间片或 yield 点；硬杀 context 要谨慎。***
