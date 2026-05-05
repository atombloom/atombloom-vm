/*
 * 浏览器用 Emscripten 导出层：仅包装 wrench 公开 C API，不依赖 argc/argv 与磁盘路径。
 * 与文档 docs/javascript-wasm-browser.md §6.3、docs_ems/README.md 一致。
 */

#include "wrench.h"

#include <emscripten.h>
#include <stdint.h>
#include <stdlib.h>

extern "C" {

EMSCRIPTEN_KEEPALIVE
WRState* wrench_wasm_new_state(int stackSize)
{
	return wr_newState(stackSize);
}

EMSCRIPTEN_KEEPALIVE
void wrench_wasm_destroy_state(WRState* wrenchState)
{
	wr_destroyState(wrenchState);
}

EMSCRIPTEN_KEEPALIVE
void wrench_wasm_load_all_libs(WRState* wrenchState)
{
	wr_loadAllLibs(wrenchState);
}

/*
 * 编译源码。成功返回 WR_ERR_None(0)，并在 linear memory 的槽位写入字节码指针与长度。
 * bytecodePtrSlot / bytecodeLenSlot：各为 4 字节可写地址（i32），由调用方在堆上分配（如 malloc(4)）。
 * 字节码缓冲区由编译器分配，须用 wrench_wasm_free 释放指针。
 */
EMSCRIPTEN_KEEPALIVE
int wrench_wasm_compile(
	const char* sourceText,
	int sourceLength,
	uint32_t bytecodePtrSlot,
	uint32_t bytecodeLenSlot)
{
	unsigned char* bytecodeBuffer = 0;
	int bytecodeLength = 0;
	WRError compileError = wr_compile(
		sourceText,
		sourceLength,
		&bytecodeBuffer,
		&bytecodeLength,
		0,
		WR_INCLUDE_GLOBALS);
	if (compileError != WR_ERR_None)
	{
		return static_cast<int>(compileError);
	}
	*reinterpret_cast<uint32_t*>(bytecodePtrSlot) =
		static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bytecodeBuffer));
	*reinterpret_cast<int32_t*>(bytecodeLenSlot) = bytecodeLength;
	return static_cast<int>(WR_ERR_None);
}

EMSCRIPTEN_KEEPALIVE
void* wrench_wasm_run(
	WRState* wrenchState,
	const unsigned char* bytecode,
	int bytecodeLength,
	int takeOwnershipOfBlock,
	int destroyContextAfterRun)
{
	return wr_run(
		wrenchState,
		bytecode,
		bytecodeLength,
		takeOwnershipOfBlock != 0,
		destroyContextAfterRun != 0);
}

EMSCRIPTEN_KEEPALIVE
void wrench_wasm_destroy_context(WRContext* scriptContext)
{
	wr_destroyContext(scriptContext);
}

EMSCRIPTEN_KEEPALIVE
void wrench_wasm_free(void* pointer)
{
	wr_free(pointer);
}

EMSCRIPTEN_KEEPALIVE
int wrench_wasm_get_last_error(WRState* wrenchState)
{
	return static_cast<int>(wr_getLastError(wrenchState));
}

} /* extern "C" */
