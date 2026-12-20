#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "ZLibWarp.h"

auto_array< BYTE > CZLib::Compress(LPCVOID pInput, DWORD nInput, DWORD* pnOutput, DWORD nSuggest)
{
	if ( ! nInput )
	{
		*pnOutput = 0;
		return auto_array< BYTE >();
	}

	*pnOutput = nSuggest ? nSuggest : compressBound( nInput );

	// Allocate a new buffer of pnOutput bytes
	auto_array< BYTE >pBuffer( new BYTE[ *pnOutput ] );
	if ( ! pBuffer.get() )
	{
		*pnOutput = 0;
		return auto_array< BYTE >();
	}

	// Compress the data at pInput into pBuffer, putting how many bytes it wrote under pnOutput
	int32_t nRes = compress2( pBuffer.get(), pnOutput, (const BYTE *)pInput, nInput, Settings.Connection.ZLibCompressionLevel );
	if ( nRes != Z_OK )
	{
		// The compress function reported error
		assert( Z_BUF_ERROR != nRes );	// TODO
		*pnOutput = 0;
		return auto_array< BYTE >();
	}

	return pBuffer;
}

BYTE* CZLib::Compress2(LPCVOID pInput, DWORD nInput, DWORD* pnOutput, DWORD nSuggest)
{
	if ( ! nInput )
	{
		*pnOutput = 0;
		return NULL;
	}

	*pnOutput = nSuggest ? nSuggest : compressBound( nInput );

	// Allocate a new buffer of pnOutput bytes
	BYTE* pBuffer = (BYTE*)malloc( *pnOutput );
	if ( ! pBuffer )
	{
		*pnOutput = 0;
		return NULL;
	}

	// Compress the data at pInput into pBuffer, putting how many bytes it wrote under pnOutput
	int32_t nRes = compress2( pBuffer, pnOutput, (const BYTE *)pInput, nInput, Settings.Connection.ZLibCompressionLevel );
	if ( nRes != Z_OK )
	{
		// The compress function reported error
		assert( Z_BUF_ERROR != nRes );	// TODO
		free( pBuffer );
		*pnOutput = 0;
		return NULL;
	}

	return pBuffer;
}

auto_array< BYTE > CZLib::Decompress(LPCVOID pInput, DWORD nInput, DWORD* pnOutput)
{
	// Guess how big the data will be decompressed, use nSuggest, or just guess it will be 3 times as big
	for ( DWORD nSuggest = nInput * 3; ; nSuggest *= 2 )
	{
		*pnOutput = nSuggest;

		auto_array< BYTE > pBuffer( new BYTE[ *pnOutput ] );
		if ( ! pBuffer.get() )
		{
			// Out of memory
			*pnOutput = 0;
			return auto_array< BYTE >();
		}

		// Uncompress the data from pInput into pBuffer, writing how big it is now in pnOutput
		int32_t nRes = uncompress( pBuffer.get(), pnOutput, (const BYTE *)pInput, nInput );
		if ( Z_OK == nRes )
			return pBuffer;

		if ( Z_BUF_ERROR != nRes )
		{
			// Decompression error
			*pnOutput = 0;
			return auto_array< BYTE >();
		}
	}
}

BYTE* CZLib::Decompress2(LPCVOID pInput, DWORD nInput, DWORD* pnOutput)
{
	BYTE* pBuffer = NULL;

	// Guess how big the data will be decompressed, use nSuggest, or just guess it will be 3 times as big
	for ( DWORD nSuggest = nInput * 3; ; nSuggest *= 2 )
	{
		*pnOutput = nSuggest;

		BYTE* pNewBuffer = (BYTE*)realloc( pBuffer, *pnOutput );
		if ( ! pNewBuffer )
		{
			// Out of memory
			free( pBuffer );
			*pnOutput = 0;
			return NULL;
		}
		pBuffer = pNewBuffer;

		// Uncompress the data from pInput into pBuffer, writing how big it is now in pnOutput
		int32_t nRes = uncompress( pBuffer, pnOutput, (const BYTE *)pInput, nInput );
		if ( Z_OK == nRes )
			return pBuffer;

		if ( Z_BUF_ERROR != nRes )
		{
			// Decompression error
			free( pBuffer );
			*pnOutput = 0;
			return NULL;
		}
	}
}
