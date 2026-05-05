#!/usr/bin/env bash
# 将 build_wasm 产物同步到本目录，并启动 HTTP（静态页 + 保存字节码 API）。
# 用法: ./serve_local.sh [端口]
# 仅本机: BIND_ADDR=127.0.0.1 ./serve_local.sh
# 后台运行（SSH 断开后仍监听；避免以前台跑导致关终端即停）:
#   BACKGROUND=1 ./serve_local.sh
# 停止后台: ./stop_local.sh
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# 仓库根目录 = wrench_server 的上一级（wrench 项目根）
repo_root="$(cd "${script_dir}/.." && pwd)"
wasm_dir="${repo_root}/build_wasm"
listen_port="${1:-8765}"
bind_address="${BIND_ADDR:-0.0.0.0}"

if [[ ! -f "${wasm_dir}/wrench.js" ]] || [[ ! -f "${wasm_dir}/wrench.wasm" ]]; then
  echo "未找到 ${wasm_dir}/wrench.js 或 wrench.wasm。" >&2
  echo "请在仓库根目录执行: make -f GNUmakefile.wasm" >&2
  exit 1
fi

cp -f "${wasm_dir}/wrench.js" "${wasm_dir}/wrench.wasm" "${script_dir}/"
mkdir -p "${script_dir}/saved_bytecode"
echo "已同步 wrench.js / wrench.wasm → ${script_dir}/"

export BIND_ADDR="${bind_address}"
echo "监听 ${bind_address}:${listen_port}"
if [[ "${BACKGROUND:-}" != "1" ]]; then
  echo "（前台运行：Ctrl+C 停止本进程；若 SSH 断线仍要服务保持，请用 BACKGROUND=1 见脚本头注释）"
else
  echo "（后台运行：SSH 可退出；停止请执行 ${script_dir}/stop_local.sh）"
fi
echo "  本机: http://127.0.0.1:${listen_port}/"
if [[ "${bind_address}" == "0.0.0.0" ]] && command -v hostname >/dev/null 2>&1; then
  for lan_ip in $(hostname -I 2>/dev/null || true); do
    [[ -z "${lan_ip}" ]] && continue
    [[ "${lan_ip}" == 127.* ]] && continue
    # 仅打印 IPv4；hostname -I 常含 IPv6，直接拼进 http:// 会得到非法 URL
    if [[ "${lan_ip}" =~ ^[0-9]+\.[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
      echo "  局域网(IPv4): http://${lan_ip}:${listen_port}/"
    fi
  done
  echo "提示: 若无法访问，请检查防火墙是否放行 TCP ${listen_port}。"
fi
echo "编译产物可保存到: ${script_dir}/saved_bytecode/（页面「写入服务器」）"

cd "${script_dir}"
if [[ "${BACKGROUND:-}" == "1" ]]; then
  log_file="${script_dir}/wrench_server.log"
  pid_file="${script_dir}/wrench_server.pid"
  nohup env BIND_ADDR="${bind_address}" python3 serve.py "${listen_port}" >>"${log_file}" 2>&1 &
  server_pid=$!
  echo "${server_pid}" >"${pid_file}"
  echo "后台 PID=${server_pid}，日志: ${log_file}，pid 文件: ${pid_file}"
  echo "停止: ${script_dir}/stop_local.sh"
  exit 0
fi

exec python3 serve.py "${listen_port}"
