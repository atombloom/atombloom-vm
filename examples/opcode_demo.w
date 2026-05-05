/*
 * opcode_demo.w — 用 Wrench 源码触发虚拟机指令（与 discrete_src/utils/opcode.h 中 WROpcode 对应）
 *
 * 编译后请用反汇编查看具体助记符（优化器可能把 LiteralInt32 收成 LiteralInt8 等变体）：
 *   ./wrench_dev -nostrict p examples/opcode_demo.w
 *
 * 本脚本大致会涉及的类型（名称以 wr_disassemble 输出为准）：
 *   - 字面量：LiteralInt8 / LiteralZero / LiteralFloat / LiteralString
 *   - 全局：LoadFromGlobal、BinaryAdditionAndStoreGlobal 等
 *   - 调用：CallFunctionByHashAndPop（如 println）
 *   - 控制流：Compare*、BZ / RelativeJump*（if / for）
 */

printSectionTitle();

var counter = 0;
counter = counter + 1;

if ( counter == 1 )
{
	println("branch: counter is 1");
}

for ( var index = 0; index < 3; index = index + 1 )
{
	println("loop index:", index);
}

var piApprox = 3.14;
println("float:", piApprox);

var message = "opcode";
println("string:", message);

function printSectionTitle()
{
	println("=== opcode demo (see opcode.h + wrench_dev p) ===");
}
