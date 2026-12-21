#pragma once

// zlib / bzip2 压缩工具函数。
// 这些操作原本是 CBuffer 的成员函数，现已拆出：CBuffer 只负责内存缓冲本身。
// 实现逐字移植自原 CBuffer 压缩代码，行为保持一致。

#include <zlib.h>

class CBuffer;

namespace RazaCompression
{
	// 就地压缩 / 解压
	BOOL Deflate( CBuffer& buffer, BOOL bIfSmaller = FALSE );
	BOOL Inflate( CBuffer& buffer );

	// 去掉 gzip 头并解压
	BOOL Ungzip( CBuffer& buffer );

	// bzip2 就地压缩 / 解压
	BOOL BZip( CBuffer& buffer );
	BOOL UnBZip( CBuffer& buffer );

	// 带 SEH 保护的 zlib 调用
	int32_t Inflate( z_streamp pStream, int32_t nFlush );
	int32_t Deflate( z_streamp pStream, int32_t nFlush );

	// 流式解压：数据从 input 流入 output，pStream 跨调用保存状态
	bool InflateStreamTo( CBuffer& input, CBuffer& output, z_streamp& pStream,
		BOOL* pbEndOfStream = NULL );
	void InflateStreamCleanup( z_streamp& pStream );
	void DeflateStreamCleanup( z_streamp& pStream );
}
