/*
 * 演示「x86 / 任意宿主」上的典型流程：
 *   1) 在 PC 上用 wrench CLI 把 .w 编成 .wbc（见 docs/tutorial-bytecode-flow-x86-esp32.md）
 *   2) 本程序只负责 fread + wr_run，不包含编译器逻辑（与 ESP32 最终形态一致）
 *
 * 编译（在 examples/ 目录）:
 *   g++ -o load_bc -I../src ../src/wrench.cpp load_bytecode_from_file.cpp
 * 运行:
 *   ./wrench_dev -nostrict c hello.w hello.wbc   # 先生成字节码
 *   ./load_bc hello.wbc
 */

#include "wrench.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

//------------------------------------------------------------------------------
// 宿主提供的 print：与官方 README 示例风格一致
static void hostPrint( WRContext* context, const WRValue* argv, const int argCount,
					   WRValue& retValue, void* userData )
{
	(void)context;
	(void)userData;
	(void)retValue;

	char stringBuffer[1024];
	for ( int argumentIndex = 0; argumentIndex < argCount; ++argumentIndex )
	{
		printf( "%s", argv[argumentIndex].asString( stringBuffer, (int)sizeof(stringBuffer) ) );
	}
}

//------------------------------------------------------------------------------
// 宿主提供的 println
static void hostPrintln( WRContext* context, const WRValue* argv, const int argCount,
						 WRValue& retValue, void* userData )
{
	hostPrint( context, argv, argCount, retValue, userData );
	printf( "\n" );
}

//------------------------------------------------------------------------------
// 将整个文件读入 malloc 缓冲区；调用方负责 free
static unsigned char* readEntireFile( const char* filePath, int* outLengthBytes )
{
	FILE* inputFile = fopen( filePath, "rb" );
	if ( !inputFile )
	{
		fprintf( stderr, "无法打开文件: %s\n", filePath );
		return 0;
	}

	if ( fseek( inputFile, 0, SEEK_END ) != 0 )
	{
		fclose( inputFile );
		return 0;
	}

	const long fileSizeLong = ftell( inputFile );
	if ( fileSizeLong <= 0 )
	{
		fclose( inputFile );
		return 0;
	}

	rewind( inputFile );

	unsigned char* fileBuffer = (unsigned char*)malloc( (size_t)fileSizeLong );
	if ( !fileBuffer )
	{
		fclose( inputFile );
		return 0;
	}

	const size_t bytesRead = fread( fileBuffer, 1, (size_t)fileSizeLong, inputFile );
	fclose( inputFile );

	if ( bytesRead != (size_t)fileSizeLong )
	{
		free( fileBuffer );
		return 0;
	}

	*outLengthBytes = (int)fileSizeLong;
	return fileBuffer;
}

//------------------------------------------------------------------------------
int main( int argumentCount, char** argumentVector )
{
	if ( argumentCount < 2 )
	{
		fprintf( stderr, "用法: %s <字节码文件.wbc>\n", argumentVector[0] );
		fprintf( stderr, "请先用: ./wrench_dev -nostrict c 脚本.w 输出.wbc\n" );
		return 1;
	}

	const char* bytecodeFilePath = argumentVector[1];
	int bytecodeLength = 0;
	unsigned char* bytecodeBuffer = readEntireFile( bytecodeFilePath, &bytecodeLength );
	if ( !bytecodeBuffer )
	{
		return 1;
	}

	WRState* wrenchState = wr_newState( 128 );
	wr_loadAllLibs( wrenchState );
	wr_registerFunction( wrenchState, "print", hostPrint );
	wr_registerFunction( wrenchState, "println", hostPrintln );

	// 与 CLI「rb」类似：仅加载字节码执行；不在此处调用 wr_compile。
	// takeOwnershipOfBlock 必须为 false：缓冲区来自 fread+malloc，不是 wr_malloc；
	// 若传 true，虚拟机会对同一块内存 wr_free，与下面的 free 冲突。
	wr_run( wrenchState, bytecodeBuffer, bytecodeLength, false, true );

	if ( wr_getLastError( wrenchState ) != WR_ERR_None )
	{
		fprintf( stderr, "运行错误: %s\n", c_errStrings[(int)wr_getLastError( wrenchState )] );
	}

	wr_destroyState( wrenchState );
	free( bytecodeBuffer );

	return 0;
}
