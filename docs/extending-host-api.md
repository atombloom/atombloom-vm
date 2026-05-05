# 扩展外设与自定义调用：是否「扩展指令」？编译器能否更新？

## 1. 「扩展指令」在 Wrench 里指什么？

**脚本侧不会增加新的字节码 opcode。**  
`discrete_src/utils/opcode.h` 里的 **`WROpcode`** 与虚拟机取指译码是 **固定集合**；官方 API **没有**「注册第 N 条自定义机器指令」这种插件点。

**推荐扩展方式**是：在 **C/C++ 宿主**里注册 **原生函数 / 库函数**，脚本里像普通函数一样调用；VM 内部仍用已有指令（如 **`CallFunctionByHash`** / **`CallLibFunction`**）完成调用。对「设备外设」而言，这通常就是你要的：**GPIO、I2C、电机等在回调里操作硬件**。

若你 **必须** 增加全新 opcode：需要 **改编译器 + 改 VM**（改 `discrete_src/cc/` 与 `discrete_src/vm/`），属于 **fork 级** 工作，不在常规扩展范围内。

---

## 2. 自定义函数调用（外设绑定）——官方支持

### 2.1 全局风格：`wr_registerFunction`

脚本里直接写函数名，例如 `pinMode( 2, 1 );`。

```492:492:src/wrench.h
void wr_registerFunction( WRState* w, const char* name, WR_C_CALLBACK function, void* usr =0 );
```

回调类型为 **`WR_C_CALLBACK`**：接收 **`WRContext*`、`argv`、`argn`、返回值 `retVal`、可选 `usr`**。适合与 **Scratch 积木一一对应** 的少量宿主 API。

### 2.2 库风格：`lib::name`：`wr_registerLibraryFunction`

脚本里写 **`device::readADC( channel )`** 这类带命名空间的调用。

```526:528:src/wrench.h
void wr_registerLibraryFunction( WRState* w, const char* signature, WR_LIB_CALLBACK function );
void wr_registerLibraryConstant( WRState* w, const char* signature, const int32_t i );
void wr_registerLibraryConstant( WRState* w, const char* signature, const float f );
```

签名为 **`<库名>::<函数名>`**（如 `"math::cos"`）。回调为 **`WR_LIB_CALLBACK`**，直接操作栈顶参数，文档见 `wrench.h` 注释。适合 **成组外设 API**。

### 2.3 参考实现

头文件说明：**可参考 `discrete_src/lib/std.cpp` 及同目录下各 `*_lib.cpp`**，按同样模式增加你的 `my_board_lib.cpp`，并在初始化时调用你的 `wr_loadMyBoardLib(w)`（自写聚合函数，风格对齐 `wr_loadAllLibs`）。

Arduino 相关已有入口，例如 **`wr_loadAllArduinoLibs`**、**`wr_loadFastLEDLib`** 等（见 `wrench.h`），可类比接到你的驱动层。

---

## 3. 「编译器是否支持更新」怎么理解？

| 含义 | 说明 |
|------|------|
| **升级 Wrench 版本** | 可以。重新编译 **`wrench` / `wrench_dev` / 固件中的 VM**；注意 **字节码与 VM 主版本匹配**，可用 **`wr_isBytecodeValid`** 做校验。 |
| **不重新发编译器、只改脚本** | 脚本 **`.w` 或字节码** 可单独更新下发；**宿主注册的 C 函数名/库名** 若与脚本一致，无需改编译器。 |
| **给语言加新语法 / 新 opcode** | 必须 **改 C++ 编译器与 VM 源码** 并回归测试，不是配置项开关。 |
| **在线热替换编译器动态库** | 嵌入式上极少这么做；一般是 **OTA 更新整个固件** 或 **仅更新脚本字节码文件**。 |

---

## 4. 与 Scratch / ESP32 的衔接建议

- 积木块 **只调用你约定好的** 一组 **`wr_registerFunction` / `wr_registerLibraryFunction` 名字**，外设细节全部在 **ESP32 的 C++** 里实现。  
- **升级固件**：可带新 VM 或新原生库；**升级用户程序**：只发新字节码即可（在版本兼容前提下）。

---

*概要：**不扩展 opcode；用宿主注册函数/库扩展外设；编译器「更新」= 换构建产物或改源码；脚本与字节码可独立迭代。***
