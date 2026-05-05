#!/usr/bin/env bash
# 运行 opcode 示例：反汇编（对照 opcode.h）→ 编译字节码 → 执行
# 用法：在仓库根目录执行: bash examples/run_opcode_demo.sh
# 或：  cd examples && bash run_opcode_demo.sh

set -euo pipefail

repoRoot="$(cd "$(dirname "$0")/.." && pwd)"
cd "$repoRoot"

wrenchBin="./wrench_dev"
if [[ ! -x "$wrenchBin" ]]; then
	echo "未找到可执行的 wrench_dev，正在编译…"
	make -f GNUmakefile dev_wrench
fi

demoSource="examples/opcode_demo.w"
bytecodeOut="/tmp/opcode_demo.wbc"

echo "========== 1) 反汇编（输出中的指令名与 opcode.h 中语义对应）=========="
"$wrenchBin" -nostrict p "$demoSource"

echo ""
echo "========== 2) 编译为原始字节码 =========="
"$wrenchBin" -nostrict c "$demoSource" "$bytecodeOut"

echo ""
echo "========== 3) 仅加载字节码运行（与 ESP32 上「只跑 VM」一致）=========="
"$wrenchBin" rb "$bytecodeOut"

echo ""
echo "完成。可自行修改 $demoSource 后重复执行本脚本。"
