# Emscripten / WebAssembly 构建说明（`docs_ems`）

本目录存放 **用 Emscripten 将 Wrench C++ 编为 WASM** 的实操说明。架构背景、宏评估与分阶段路线见主文档：[../docs/javascript-wasm-browser.md](../docs/javascript-wasm-browser.md)。

---

## 1. 环境

1. 安装官方 [emsdk](https://github.com/emscripten-core/emsdk)。
2. 每个要使用 `em++` 的终端中执行（路径按你的安装位置修改）：

   ```bash
   source /path/to/emsdk/emsdk_env.sh
   ```

3. 确认工具在 `PATH` 中：

   ```bash
   em++ --version
   ```

仓库根目录的 **`GNUmakefile.wasm`** 默认使用 `EMXX ?= em++`，可通过环境变量 `EMXX` 覆盖。

---

## 2. 如何编译（当前 Makefile 能力）

在**仓库根目录**执行：

```bash
make -f GNUmakefile.wasm check-emcc   # 可选：检查 em++ 是否可用
make -f GNUmakefile.wasm              # 默认：链接生成 build_wasm/wrench.js + build_wasm/wrench.wasm
```

若**只要目标文件**（不链出 JS），可显式：

```bash
make -f GNUmakefile.wasm objs
```

清理中间产物与胶水输出：

```bash
make -f GNUmakefile.wasm clean-wasm
```

### 2.1 编译选项约定

- 与桌面 `g++` 一致：**`-iquote discrete_src -I.`**、**`-std=c++98`**（可在 `GNUmakefile.wasm` 中调整 `C_VER`）。
- 首版默认**不**定义 **`WRENCH_LINUX_FILE_IO`**（纯内存编译/运行，减少 POSIX 与虚拟 FS 依赖）。若需要脚本里的 `io::*` 且接受 Emscripten MEMFS 等语义，需同时覆盖**编译**与**链接**所用标志，例如：

  ```bash
  make -f GNUmakefile.wasm clean-wasm
  make -f GNUmakefile.wasm WASM_FLAGS='-O2 -iquote discrete_src -I. -std=c++98 -MD -DWRENCH_LINUX_FILE_IO' \
    WASM_LINK_FLAGS='-O2 -iquote discrete_src -I. -std=c++98 -DWRENCH_LINUX_FILE_IO'
  ```

### 2.2 薄封装源文件

- **`discrete_src/wasm/wrench_wasm_bindings.cpp`**：`extern "C"` + `EMSCRIPTEN_KEEPALIVE`，导出供 JS 调用的符号（见下节）。

---

## 3. 会生成哪些文件

| 路径 | 说明 |
|------|------|
| **`build_wasm/wrench.js`** | Emscripten **胶水脚本**（默认使用 `-sMODULARIZE=1`，工厂函数名为 **`createWrenchModule`**）。 |
| **`build_wasm/wrench.wasm`** | **WebAssembly 二进制**（与 `wrench.js` 成对出现；部署时须让浏览器能按相对路径加载，必要时在 JS 里配置 `Module.locateFile`）。 |
| **`build_wasm/*.o`** | 离散源与绑定 `.cpp` 编译出的**目标文件**（中间产物）。 |
| **`build_wasm/*.d`** | `gcc -MD` 生成的依赖文件，供 `make` 增量编译使用。 |

`build_wasm/` 已列入仓库根目录 `.gitignore`，一般不会提交到版本库。

### 3.1 从 JS 可调用的导出函数（C 名）

由 `GNUmakefile.wasm` 中 `-sEXPORTED_FUNCTIONS` 与绑定层共同约定（前缀下划线为 Emscripten 惯例）：

| 符号 | 作用概要 |
|------|----------|
| `_malloc` / `_free` | 与堆交互（写 UTF-8 源码、读写字节码槽位等）。 |
| `_wrench_wasm_new_state` / `_wrench_wasm_destroy_state` | 创建 / 销毁 `WRState`。 |
| `_wrench_wasm_load_all_libs` | 等价于 `wr_loadAllLibs`。 |
| `_wrench_wasm_compile` | 编译：向两个 **i32 槽位**（堆上地址）写入字节码指针与长度；返回 `WRError`（`0` 为成功）。 |
| `_wrench_wasm_run` | 运行字节码，返回 `WRContext*`（指针当作整数传递）。 |
| `_wrench_wasm_destroy_context` | 销毁上下文。 |
| `_wrench_wasm_free` | 释放编译器分配的 bytecode（`wr_free`）。 |
| `_wrench_wasm_get_last_error` | `wr_getLastError` 的整型结果。 |

具体参数与内存约定以 **`discrete_src/wasm/wrench_wasm_bindings.cpp`** 为准；前端可用 `-sEXPORTED_RUNTIME_METHODS` 中的 **`ccall` / `cwrap` / `HEAPU8` / `getValue` / `setValue`** 等辅助访问线性内存。

---

## 4. 部署说明

### 4.1 需要发布哪些文件

| 是否发布 | 文件 | 说明 |
|----------|------|------|
| **否** | `build_wasm/*.o`、`*.d` | 仅构建机使用，勿上传到 CDN 或站点。 |
| **是** | **`wrench.js`** | Emscripten 胶水；页面通过 `<script src="...">` 或打包器引入。 |
| **是** | **`wrench.wasm`** | 与 `wrench.js` **成对**部署；默认由胶水按**相对 URL** 拉取（通常与 `.js` 同目录即可）。 |

若将来在 `GNUmakefile.wasm` 中增加 **`-sSINGLE_FILE=1`**，可只部署**单个**更大的 `wrench.js`（当前默认**未**开启）。

### 4.2 静态目录与 URL

- 将 **`wrench.js`** 与 **`wrench.wasm`** 拷到同一静态目录，例如 `https://example.com/wasm/wrench.js` 与 `https://example.com/wasm/wrench.wasm`。
- **不要**只拷贝 `.js` 而漏掉 `.wasm**，否则运行时会在控制台报 **failed to fetch wasm** 之类错误。
- 若 `.wasm` 实际 URL 与胶水默认推断不一致（例如 CDN 路径、文件名带 hash），在创建模块时传入 **`locateFile`**：

```javascript
const Module = await createWrenchModule({
  locateFile: (path, prefix) => {
    if (path.endsWith('.wasm')) {
      return 'https://cdn.example.com/assets/wrench.wasm';
    }
    return prefix + path;
  },
});
```

### 4.3 本地试跑：`wrench_server`

浏览器打开 `file://` 时加载 WASM 常受安全策略限制，**请用 HTTP(S) 提供静态文件**。

测试页与小型 HTTP 服务已放在仓库 **`wrench_server/`**（相对 `GNUmakefile.wasm` 所在根目录为 `./wrench_server`，即本说明所在 `docs_ems` 的**上一级**下的子目录）。先编译 WASM，再启动服务：

```bash
# 仓库根目录
make -f GNUmakefile.wasm
chmod +x wrench_server/serve_local.sh wrench_server/stop_local.sh   # 仅需首次
./wrench_server/serve_local.sh          # 默认 0.0.0.0:8765（局域网可访问）
./wrench_server/serve_local.sh 8080     # 指定端口
BIND_ADDR=127.0.0.1 ./wrench_server/serve_local.sh   # 仅本机
# 远程 SSH：退出后仍要保持服务 → 后台（日志 wrench_server/wrench_server.log）
BACKGROUND=1 ./wrench_server/serve_local.sh
./wrench_server/stop_local.sh           # 在远端停止后台进程
```

**`serve_local.sh` 会：**

1. 将 **`build_wasm/wrench.js`**、**`build_wasm/wrench.wasm`** 复制到 **`wrench_server/`**（与 `index.html` 同目录，便于相对路径加载）。
2. 运行 **`wrench_server/serve.py`**：提供静态文件，并实现 **`POST /api/save_bytecode?name=文件名`**，将请求体（原始字节）写入 **`wrench_server/saved_bytecode/`**（文件名仅限安全字符，见 `serve.py`）。

终端会打印本机与局域网 URL。测试页支持：

- **下载字节码到本机**：浏览器下载（Blob），不经过服务器落盘。
- **写入服务器**：把最近一次成功编译的字节码 POST 到上述 API，保存在运行 `serve.py` 的那台机器上的 **`saved_bytecode/`**。

更多说明见 **[wrench_server/README.md](../wrench_server/README.md)**。

若不用脚本、仅手动拷贝产物，也可：

```bash
cp build_wasm/wrench.js build_wasm/wrench.wasm wrench_server/
cd wrench_server && python3 serve.py 8765
```

### 4.4 服务器配置要点

- **MIME**：`.wasm` 应答类型应为 **`application/wasm`**（多数现代静态服务器已默认正确；异常时 nginx 等需显式配置）。
- **跨域**：若 **HTML 与 `wrench.js` 不同源**，需保证脚本与 WASM 请求均满足 CORS；同目录同站点部署最简单。
- **缓存**：上线后可对 `wrench.wasm` 做较长缓存，但更新版本时需换 URL 或刷新缓存，避免旧 WASM 与新版 JS 混用。
- **安全头**：若整站启用严格的 **COOP/COEP**（跨域隔离），需确认与 Emscripten 产物及 `SharedArrayBuffer` 等需求一致；仅使用默认胶水、无特殊原子/线程时一般无额外要求，遇问题时查阅当前 [Emscripten 文档](https://emscripten.org/docs/getting_started/FAQ.html)。

### 4.5 Web Worker（可选）

在 **Worker** 中加载时，同样传入 `createWrenchModule` 的配置，并确保 Worker 内能 `importScripts('wrench.js')` 或通过打包工具注入等价逻辑；`.wasm` 的抓取仍须可通过 `locateFile` 或相对路径解析。适合避免大块编译/运行阻塞主线程 UI。

---

## 5. 页面中使用说明

### 5.1 加载顺序与模块化入口

当前链接选项为 **`-sMODULARIZE=1`、`-sEXPORT_NAME=createWrenchModule`**，因此：

1. 先让页面加载 **`wrench.js`**（会定义全局函数 **`createWrenchModule`**）。
2. **调用** `createWrenchModule(optionalConfig)`：在较新的 Emscripten 上通常返回 **`Promise<Module>`**，需 **`await`**（或 `.then`）后再访问 `Module.ccall`、`Module._malloc` 等。

### 5.2 最小流程：编译源码并运行

下列示例假设脚本**不依赖**你在 C++ 里注册的宿主函数（例如 `print`）；仅使用语言与标准库可表达的语句（如变量赋值）。若脚本调用了未注册的宿主函数，运行会报错，需在绑定层用 `EM_JS` / `wr_registerFunction` 等扩展（见 [extending-host-api.md](../docs/extending-host-api.md)）。

**内存约定简述：**

- **`wrench_wasm_compile`**：在调用前于 WASM 堆上分配 **两个 32 位槽位**（各 `malloc(4)`），用于写回**字节码指针**与**长度**；源码缓冲区放在堆上时，推荐用浏览器 **`TextEncoder` + `Module.HEAPU8.set`**，或 Emscripten 的 **`stringToUTF8`**（并确保 **`lengthBytesUTF8`** 已列入 `EXPORTED_RUNTIME_METHODS`，本仓库 `GNUmakefile.wasm` 已加入）。
- **`wrench_wasm_run`** 的 **`takeOwnershipOfBlock`**：若为 **`1`**，运行时按 `wr_malloc` 语义接管字节码缓冲区，**不要**再对该指针调用 `wrench_wasm_free`；若为 **`0`**，则由你在适当时机 `wrench_wasm_free` 释放字节码。
- 下例使用 **`takeOwnershipOfBlock = 1`**、**`destroyContext = 1`**，便于一次性执行后释放上下文（与 `examples/basic.cpp` 中传入 `true` 接管 bytecode 的思路一致）。

```html
<!DOCTYPE html>
<html lang="zh-CN">
<head>
  <meta charset="utf-8" />
  <title>Wrench WASM 最小示例</title>
</head>
<body>
  <pre id="out"></pre>
  <script src="wrench.js"></script>
  <script>
    const log = (message) => {
      document.getElementById('out').textContent += message + '\n';
    };

    async function main() {
      const Module = await createWrenchModule();
      const defaultStack = 65536;
      const wrenchState = Module.ccall(
        'wrench_wasm_new_state',
        'number',
        ['number'],
        [defaultStack]
      );
      Module.ccall('wrench_wasm_load_all_libs', null, ['number'], [wrenchState]);

      const sourceText = 'var x = 1;';
      const utf8Bytes = new TextEncoder().encode(sourceText);
      const sourceByteLength = utf8Bytes.length;
      const sourcePointer = Module._malloc(sourceByteLength + 1);
      Module.HEAPU8.set(utf8Bytes, sourcePointer);
      Module.HEAPU8[sourcePointer + sourceByteLength] = 0;

      const bytecodePointerSlot = Module._malloc(4);
      const bytecodeLengthSlot = Module._malloc(4);

      const compileError = Module.ccall(
        'wrench_wasm_compile',
        'number',
        ['number', 'number', 'number', 'number'],
        [sourcePointer, sourceByteLength, bytecodePointerSlot, bytecodeLengthSlot]
      );
      Module._free(sourcePointer);

      if (compileError !== 0) {
        log('编译错误码: ' + compileError);
        Module._free(bytecodePointerSlot);
        Module._free(bytecodeLengthSlot);
        Module.ccall('wrench_wasm_destroy_state', null, ['number'], [wrenchState]);
        return;
      }

      const bytecodePointer = Module.getValue(bytecodePointerSlot, 'i32');
      const bytecodeLength = Module.getValue(bytecodeLengthSlot, 'i32');
      Module._free(bytecodePointerSlot);
      Module._free(bytecodeLengthSlot);

      Module.ccall(
        'wrench_wasm_run',
        'number',
        ['number', 'number', 'number', 'number', 'number'],
        [wrenchState, bytecodePointer, bytecodeLength, 1, 1]
      );

      const lastError = Module.ccall(
        'wrench_wasm_get_last_error',
        'number',
        ['number'],
        [wrenchState]
      );
      log('运行后 wr_getLastError: ' + lastError);

      Module.ccall('wrench_wasm_destroy_state', null, ['number'], [wrenchState]);
    }

    main().catch((error) => log(String(error)));
  </script>
</body>
</html>
```

将上述 HTML 与 **`wrench.js`、`wrench.wasm`** 放在同一目录，按 §4.3 用本地 HTTP 打开即可验证。

**源码长度：** `wr_compile` 的第二个参数是 **UTF-8 字节数**，不是 Unicode 码点个数。上例用 **`new TextEncoder().encode(sourceText).length`**；若错误地传入 `sourceText.length`，含中文等非 ASCII 源码时会编译异常。

### 5.3 使用 `cwrap` 简化重复调用

多次编译/运行时可把导出函数缓存在变量中，减少字符串查找开销：

```javascript
const wasmNewState = Module.cwrap('wrench_wasm_new_state', 'number', ['number']);
const wasmDestroyState = Module.cwrap('wrench_wasm_destroy_state', null, ['number']);
const wasmLoadAllLibs = Module.cwrap('wrench_wasm_load_all_libs', null, ['number']);
const wasmCompile = Module.cwrap('wrench_wasm_compile', 'number', ['number', 'number', 'number', 'number']);
const wasmRun = Module.cwrap('wrench_wasm_run', 'number', ['number', 'number', 'number', 'number', 'number']);
const wasmFree = Module.cwrap('wrench_wasm_free', null, ['number']);
```

### 5.4 调试建议

- 打开浏览器**开发者工具**：**Console** 查看胶水或 WASM 加载错误；**Network** 确认 **`wrench.wasm` 状态码 200** 且 MIME 合理。
- 编译失败时 **`wrench_wasm_compile` 的返回值**为 **`WRError` 枚举**（非零即失败）；需要可读错误信息时，应在 C++ 绑定中增加带 **`WRstr* errMsg`** 的 `wr_compile` 包装并在后续导出给 JS（当前绑定未封装 errMsg）。

---

## 6. 延伸阅读

| 主题 | 位置 |
|------|------|
| 是否官方 JS 版、WASM 路线、Scratch 关系 | [../docs/javascript-wasm-browser.md](../docs/javascript-wasm-browser.md) §1–§4 |
| 宏（`WRENCH_LINUX_FILE_IO`、TCP、`time::ms` 等） | 同文档 §5 |
| 链接选项、绑定文件建议、前端最小流程 | 同文档 §6.2–§6.5 |
| 扩展宿主 API | [../docs/extending-host-api.md](../docs/extending-host-api.md) |
