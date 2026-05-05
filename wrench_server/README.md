# wrench_server

浏览器内 **Wrench WASM 编译 / 运行** 的静态站点目录，位于仓库 **`wrench/wrench_server/`**（相对 `GNUmakefile.wasm` 所在根为 `./wrench_server`）。

## 使用前

在仓库根目录生成 WASM 胶水：

```bash
make -f GNUmakefile.wasm
```

## 启动服务

```bash
cd wrench_server
chmod +x serve_local.sh stop_local.sh   # 首次
./serve_local.sh           # 前台，默认 0.0.0.0:8765
./serve_local.sh 8080      # 指定端口
BIND_ADDR=127.0.0.1 ./serve_local.sh   # 仅本机
```

脚本会把 `../build_wasm/wrench.js` 与 `wrench.wasm` 复制到本目录，并运行 `serve.py`。

### 远程 SSH：不要以前台独占会话

以前台运行 `./serve_local.sh` 时，**Ctrl+C 会结束 Python**，这是正常现象；若你希望 **关掉笔记本 / 退出 SSH 后服务仍在远端运行**，请用**后台模式**或 **tmux**：

**方式 A — 后台 + nohup（推荐）**

```bash
BACKGROUND=1 ./serve_local.sh
# 之后可安全 exit 断开 SSH；日志在 wrench_server.log
./stop_local.sh    # 在远端再次登录后停止
```

**方式 B — tmux / screen**

```bash
tmux new -s wrench
./serve_local.sh
# 按 Ctrl+B 再按 D 脱离会话；断 SSH 后进程仍在
# 恢复: tmux attach -t wrench
```

**方式 C — 误按 Ctrl+C 导致 SSH 断开（Windows 客户端）**

部分终端会把快捷键发给本地。若 SSH 异常断开，到远端检查是否仍有 `python3 serve.py`（`pgrep -af serve.py`），必要时用 **方式 A** 重启。

## 保存字节码

- **下载到本机磁盘**：页面「下载字节码」使用浏览器下载（与运行 `serve_local.sh` 的机器无关）。
- **写入运行服务的机器**：页面「写入服务器」通过 `POST /api/save_bytecode?name=文件名` 写入本目录下的 **`saved_bytecode/`**（文件名仅允许字母、数字、`.`、`_`、`-`）。

详见上级文档：`docs_ems/编译到EMS_README.md` §4.3。
