#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "ZLibWarp.h"

std::unique_ptr< uint8_t[] > CZLib::Compress(LPCVOID pInput, uint32_t nInput, uint32_t* pnOutput, uint32_t nSuggest)
{
	if ( ! nInput )
	{
		*pnOutput = 0;
		return std::unique_ptr< uint8_t[] >();
	}

	*pnOutput = nSuggest ? nSuggest : compressBound( nInput );

	// Allocate a new buffer of pnOutput bytes
	std::unique_ptr< uint8_t[] >pBuffer( new uint8_t[ *pnOutput ] );
	if ( ! pBuffer.get() )
	{
		*pnOutput = 0;
		return std::unique_ptr< uint8_t[] >();
	}

	// Compress the data at pInput into pBuffer, putting how many bytes it wrote under pnOutput
	int32_t nRes = compress2( pBuffer.get(), (uLongf*)pnOutput, (const uint8_t *)pInput, (uLong)nInput, Settings.Connection.ZLibCompressionLevel );
	if ( nRes != Z_OK )
	{
		// The compress function reported error
		assert( Z_BUF_ERROR != nRes );	// TODO
		*pnOutput = 0;
		return std::unique_ptr< uint8_t[] >();
	}

	return pBuffer;
}

uint8_t* CZLib::Compress2(LPCVOID pInput, uint32_t nInput, uint32_t* pnOutput, uint32_t nSuggest)
{
	if ( ! nInput )
	{
		*pnOutput = 0;
		return NULL;
	}

	*pnOutput = nSuggest ? nSuggest : compressBound( nInput );

	// Allocate a new buffer of pnOutput bytes
	uint8_t* pBuffer = (uint8_t*)malloc( *pnOutput );
	if ( ! pBuffer )
	{
		*pnOutput = 0;
		return NULL;
	}

	// Compress the data at pInput into pBuffer, putting how many bytes it wrote under pnOutput
	int32_t nRes = compress2( pBuffer, (uLongf*)pnOutput, (const uint8_t *)pInput, (uLong)nInput, Settings.Connection.ZLibCompressionLevel );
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

std::unique_ptr< uint8_t[] > CZLib::Decompress(LPCVOID pInput, uint32_t nInput, uint32_t* pnOutput)
{
	// Guess how big the data will be decompressed, use nSuggest, or just guess it will be 3 times as big
	for ( uint32_t nSuggest = nInput * 3; ; nSuggest *= 2 )
	{
		*pnOutput = nSuggest;

		std::unique_ptr< uint8_t[] > pBuffer( new uint8_t[ *pnOutput ] );
		if ( ! pBuffer.get() )
		{
			// Out of memory
			*pnOutput = 0;
			return std::unique_ptr< uint8_t[] >();
		}

		// Uncompress the data from pInput into pBuffer, writing how big it is now in pnOutput
		int32_t nRes = uncompress( pBuffer.get(), (uLongf*)pnOutput, (const uint8_t *)pInput, (uLong)nInput );
		if ( Z_OK == nRes )
			return pBuffer;

		if ( Z_BUF_ERROR != nRes )
		{
			// Decompression error
			*pnOutput = 0;
			return std::unique_ptr< uint8_t[] >();
		}
	}
}

uint8_t* CZLib::Decompress2(LPCVOID pInput, uint32_t nInput, uint32_t* pnOutput)
{
	uint8_t* pBuffer = NULL;

	// Guess how big the data will be decompressed, use nSuggest, or just guess it will be 3 times as big
	for ( uint32_t nSuggest = nInput * 3; ; nSuggest *= 2 )
	{
		*pnOutput = nSuggest;

		uint8_t* pNewBuffer = (uint8_t*)realloc( pBuffer, *pnOutput );
		if ( ! pNewBuffer )
		{
			// Out of memory
			free( pBuffer );
			*pnOutput = 0;
			return NULL;
		}
		pBuffer = pNewBuffer;

		// Uncompress the data from pInput into pBuffer, writing how big it is now in pnOutput
		int32_t nRes = uncompress( pBuffer, (uLongf*)pnOutput, (const uint8_t *)pInput, (uLong)nInput );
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
