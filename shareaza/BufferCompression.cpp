// zlib / bzip2 压缩工具函数实现。
// 行为逐字移植自原 CBuffer 压缩代码，仅把成员访问改为公开 API + 临时缓冲。

#include "StdAfx.h"
#include "BufferCompression.h"

#include "Buffer.h"
#include "ZLibWarp.h"

#include <algorithm>
#include <memory>
#include <vector>

namespace RazaCompression
{

BOOL Deflate( CBuffer& buffer, BOOL bIfSmaller )
{
	// 若调用方要求避免压缩小缓冲区，不足 45 字节直接返回失败
	if ( bIfSmaller && buffer.GetCount() < 45 )
		return FALSE;

	uint32_t nCompress = 0;
	uint8_t* pCompress = CZLib::Compress2( buffer.GetData(), buffer.GetCount(), &nCompress );
	if ( ! pCompress )
		return FALSE;

	// 压缩后反而变大，且调用方要求避免 - 放弃压缩
	if ( bIfSmaller && nCompress >= buffer.GetCount() )
	{
		free( pCompress );
		return FALSE;
	}

	buffer.Clear();
	buffer.Add( pCompress, nCompress );
	free( pCompress );

	return TRUE;
}

BOOL Inflate( CBuffer& buffer )
{
	uint32_t nCompress = 0;
	uint8_t* pCompress = CZLib::Decompress2( buffer.GetData(), buffer.GetCount(), &nCompress );
	if ( ! pCompress )
		return FALSE;

	buffer.Clear();
	buffer.Add( pCompress, nCompress );
	free( pCompress );

	return TRUE;
}

BOOL Ungzip( CBuffer& buffer )
{
	// 至少要有 10 字节的 gzip 头
	if ( buffer.GetCount() < 10 ) return FALSE;

	if ( buffer.GetData()[0] != 0x1F || buffer.GetData()[1] != 0x8B ||
		buffer.GetData()[2] != 8 ) return FALSE;

	const uint8_t nFlags = buffer.GetData()[3];
	buffer.Remove( 10 );

	if ( nFlags & 0x04 )
	{
		if ( buffer.GetCount() < 2 ) return FALSE;
		const uint16_t nLen = *reinterpret_cast< const uint16_t* >( buffer.GetData() );
		if ( buffer.GetCount() - 2 < nLen ) return FALSE;
		buffer.Remove( nLen + 2 );
	}

	if ( nFlags & 0x08 )
	{
		uint32_t i = 0;
		for ( ; buffer.GetData()[i] && i < buffer.GetCount(); ++i );
		if ( i == buffer.GetCount() ) return FALSE;
		buffer.Remove( i + 1 );
	}

	if ( nFlags & 0x10 )
	{
		uint32_t i = 0;
		for ( ; buffer.GetData()[i] && i < buffer.GetCount(); ++i );
		if ( i == buffer.GetCount() ) return FALSE;
		buffer.Remove( i + 1 );
	}

	if ( nFlags & 0x02 )
	{
		if ( buffer.GetCount() < 2 ) return FALSE;
		buffer.Remove( 2 );
	}

	// 去掉尾部 8 字节校验
	if ( buffer.GetCount() <= 8 ) return FALSE;
	const uint32_t nPayload = buffer.GetCount() - 8;
	std::vector< uint8_t > pPayload( buffer.GetData(), buffer.GetData() + nPayload );

	// 解压结果预估不超过 6 倍
	CBuffer pOutput;
	uint32_t nLength = nPayload * 6;
	for (;;)
	{
		if ( ! pOutput.EnsureBuffer( nLength ) )
			return FALSE;

		std::unique_ptr< z_stream > pStream( new z_stream );
		ZeroMemory( pStream.get(), sizeof( z_stream ) );
		if ( Z_OK != inflateInit2( pStream.get(), -MAX_WBITS ) )
			return FALSE;

		pStream->next_in   = pPayload.data();
		pStream->avail_in  = static_cast< uInt >( nPayload );
		pStream->next_out  = pOutput.GetData();
		pStream->avail_out = static_cast< uInt >( pOutput.GetBufferSize() );

		const int32_t nRes = Inflate( pStream.get(), Z_FINISH );

		if ( Z_STREAM_END == nRes )
		{
			buffer.Clear();
			buffer.Add( pOutput.GetData(),
				pOutput.GetBufferSize() - pStream->avail_out );

			inflateEnd( pStream.get() );
			return TRUE;
		}
		else if ( Z_BUF_ERROR == nRes )
		{
			nLength *= 2;
			inflateEnd( pStream.get() );
		}
		else
		{
			inflateEnd( pStream.get() );
			return FALSE;
		}
	}
}

int32_t Inflate( z_streamp pStream, int32_t nFlush )
{
	__try
	{
		return inflate( pStream, nFlush );
	}
	__except( EXCEPTION_EXECUTE_HANDLER )
	{
		return Z_STREAM_ERROR;
	}
}

int32_t Deflate( z_streamp pStream, int32_t nFlush )
{
	__try
	{
		return deflate( pStream, nFlush );
	}
	__except( EXCEPTION_EXECUTE_HANDLER )
	{
		return Z_STREAM_ERROR;
	}
}

bool InflateStreamTo( CBuffer& input, CBuffer& output, z_streamp& pStream, BOOL* pbEndOfStream )
{
	// 没有待解压数据就是成功
	if ( ! input.GetCount() )
		return true;

	if ( ! pStream )
	{
		pStream = new z_stream;
		ZeroMemory( pStream, sizeof( z_stream ) );
		if ( inflateInit( pStream ) != Z_OK )
		{
			delete pStream;
			pStream = NULL;
			return false;
		}
	}

	pStream->avail_in = static_cast< uInt >( min( (size_t)input.GetCount(), (size_t)UINT_MAX ) );

	int32_t nResult = Z_OK;
	do
	{
		const size_t nLength = max( output.GetBufferFree(), (size_t)1024ul );

		// 用临时块承接解压结果，避免依赖 CBuffer 内部长度字段
		CBuffer pChunk;
		if ( ! pChunk.EnsureBuffer( nLength ) )
			break;

		pStream->next_in   = input.GetData();
		pStream->next_out  = pChunk.GetData();
		pStream->avail_out = static_cast< uInt >( nLength );

		nResult = Inflate( pStream, Z_SYNC_FLUSH );

		switch ( nResult )
		{
		case Z_NEED_DICT:
		case Z_DATA_ERROR:
		case Z_MEM_ERROR:
			break;

		default:
			output.Add( pChunk.GetData(), nLength - pStream->avail_out );
			input.Remove( pStream->total_in );
			pStream->total_out = 0ul;
			pStream->total_in  = 0ul;
		}
	} while ( pStream->avail_out == 0u );

	// 数据还不够解压时 inflate 返回 Z_BUF_ERROR，忽略并等待下一次
	if ( nResult == Z_BUF_ERROR )
		nResult = Z_OK;

	if ( nResult != Z_OK )
		InflateStreamCleanup( pStream );

	if ( pbEndOfStream )
		*pbEndOfStream = ( nResult == Z_STREAM_END );

	return ( nResult == Z_OK || nResult == Z_STREAM_END );
}

void InflateStreamCleanup( z_streamp& pStream )
{
	if ( pStream )
	{
		__try
		{
			inflateEnd( pStream );
		}
		__except( EXCEPTION_EXECUTE_HANDLER )
		{
		}
		delete pStream;
		pStream = NULL;
	}
}

void DeflateStreamCleanup( z_streamp& pStream )
{
	if ( pStream )
	{
		__try
		{
			deflateEnd( pStream );
		}
		__except( EXCEPTION_EXECUTE_HANDLER )
		{
		}
		delete pStream;
		pStream = NULL;
	}
}

BOOL BZip( CBuffer& buffer )
{
	UINT nOutSize = buffer.GetCount() / 2;
	for (;;)
	{
		std::vector< uint8_t > pOutBuf( nOutSize );
		int32_t err = BZ2_bzBuffToBuffCompress(
			reinterpret_cast< char* >( pOutBuf.data() ), &nOutSize,
			reinterpret_cast< char* >( buffer.GetData() ), buffer.GetCount(), 9, 0, 30 );

		if ( err == BZ_OK )
		{
			buffer.Clear();
			buffer.Add( pOutBuf.data(), nOutSize );
			return TRUE;
		}
		else if ( err == BZ_OUTBUFF_FULL )
			nOutSize *= 2;
		else
			return FALSE;
	}
}

BOOL UnBZip( CBuffer& buffer )
{
	UINT nOutSize = buffer.GetCount() * 3;
	for (;;)
	{
		std::vector< uint8_t > pOutBuf( nOutSize );
		int32_t err = BZ2_bzBuffToBuffDecompress(
			reinterpret_cast< char* >( pOutBuf.data() ), &nOutSize,
			reinterpret_cast< char* >( buffer.GetData() ), buffer.GetCount(), 0, 0 );

		if ( err == BZ_OK )
		{
			buffer.Clear();
			buffer.Add( pOutBuf.data(), nOutSize );
			return TRUE;
		}
		else if ( err == BZ_OUTBUFF_FULL )
			nOutSize *= 2;
		else
			return FALSE;
	}
}

} // namespace RazaCompression
