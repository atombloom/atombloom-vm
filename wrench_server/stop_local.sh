#!/usr/bin/env bash
# 结束由 BACKGROUND=1 ./serve_local.sh 启动的后台 serve.py
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
pid_file="${script_dir}/wrench_server.pid"

if [[ ! -f "${pid_file}" ]]; then
  echo "未找到 ${pid_file}（可能没有以后台方式启动过）。" >&2
  exit 1
fi

server_pid="$(cat "${pid_file}")"
if kill -0 "${server_pid}" 2>/dev/null; then
  kill "${server_pid}"
  echo "已发送 SIGTERM 至 PID ${server_pid}"
else
  echo "进程 ${server_pid} 已不存在，删除陈旧 pid 文件。"
fi
rm -f "${pid_file}"
