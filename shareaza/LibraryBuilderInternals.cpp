#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Library.h"
#include "LibraryMaps.h"
#include "SharedFile.h"
#include "LibraryFolders.h"
#include "LibraryBuilder.h"
#include "LibraryBuilderInternals.h"

#include "Buffer.h"
#include "Schema.h"
#include "XML.h"
#include "BTInfo.h"

#define ReadDwordOrBreak(hFile, nID, nRead) \
	if ( ! ReadFile( hFile, &nID, 4, (LPDWORD)(LPDWORD)&nRead, NULL ) || nRead != 4 ) break;

#define ReadValueOrFail(hFile, nID, nRead, nValue, nFile) \
	if ( ! ReadFile( hFile, &nID, 4, (LPDWORD)(LPDWORD)&nRead, NULL ) || nRead != 4 || nID != nValue ) return false;

const wchar_t* GetColorsByBits(uint32_t nBits)
{
	if ( nBits == 0 )
		return L"";
	else if ( nBits == 1 )
		return L"2";
	else if ( nBits == 2 )
		return L"4";
	else if ( nBits <= 4 )
		return L"16";
	else if ( nBits <= 8)
		return L"256";
	else if ( nBits <= 16 )
		return L"64K";
	else if ( nBits <= 24 )
		return L"16.7M";
	else
		return L"16.7M + Alpha";
}


//////////////////////////////////////////////////////////////////////
// CLibraryBuilderInternals extract metadata (threaded)

bool CLibraryBuilderInternals::ExtractMetadata(uint32_t nIndex, const std::wstring& strPath, HANDLE hFile)
{
	std::wstring strType = PathFindExtension( strPath.c_str() );
	for ( auto& ch : strType ) ch = towlower( ch );

	if ( strType == L".mp3" || strType == L".mpc" ||
		 strType == L".mpp" || strType == L".mp+" )
	{
		if ( !Settings.Library.ScanMP3 )
			return false;
		bool bGood = false;
		if ( ReadAPE( nIndex, hFile, true ) )
			bGood = true;
		if ( ! bGood )
			bGood = ReadMP3Frames( nIndex, hFile );
		if ( bGood )
			return true;
	}
	else if ( strType == L".exe" || strType == L".dll" )
	{
		if ( !Settings.Library.ScanEXE )
			return false;
		return ReadVersion( nIndex, strPath.c_str() );
	}
	else if ( strType == L".msi" )
	{
		if ( !Settings.Library.ScanMSI )
			return false;
		return ReadMSI( nIndex, strPath.c_str() );
	}
	else if ( strType == L".flv" )
	{
		if ( !Settings.Library.ScanFLV )
			return false;
		if ( ! ReadFLV( nIndex, hFile ) )
			return true;
	}
	else if ( strType == L".asf" || strType == L".wma" || strType == L".wmv" )
	{
		if ( !Settings.Library.ScanASF )
			return false;
		if ( ! ReadASF( nIndex, hFile ) )
			return true;
	}
	else if ( strType == L".avi" )
	{
		if ( !Settings.Library.ScanAVI )
			return false;
		if ( ReadAVI( nIndex, hFile ) )
			return true;
		// Fall-back
		if ( ReadMPEG( nIndex, hFile ) )
			return true;
	}
	else if ( strType == L".mpg" || strType == L".mpeg" )
	{
		if ( !Settings.Library.ScanMPEG )
			return false;
		if ( ReadMPEG( nIndex, hFile ) )
			return true;
		// Fall-back
		if ( ReadAVI( nIndex, hFile ) )
			return true;
	}
	else if ( strType == L".ogg" )
	{
		if ( !Settings.Library.ScanOGG )
			return false;
		if ( ReadOGG( nIndex, hFile ) )
			return true;
	}
	else if ( strType == L".ape" || strType == L".mac" || strType == L".apl" )
	{
		if ( !Settings.Library.ScanAPE )
			return false;
		if ( ReadAPE( nIndex, hFile, false ) )
			return true;
	}
	else if ( strType == L".pdf" )
	{
		if ( !Settings.Library.ScanPDF )
			return false;
		return ReadPDF( nIndex, hFile, strPath.c_str() );
	}
	else if ( strType == L".chm" )
	{
		if ( !Settings.Library.ScanCHM )
			return false;
		return ReadCHM( nIndex, hFile, strPath.c_str() );
	}
	else if ( strType == L".torrent" )
	{
		return ReadTorrent( nIndex, hFile, strPath.c_str() );
	}
	else if ( strType == L".djvu" ||
		strType == L".djv" )
	{
		return ReadDJVU( nIndex, hFile );
	}
	else
		return false;

	LibraryBuilder.SubmitCorrupted( nIndex );
	return false;
}

bool CLibraryBuilderInternals::ExtractProperties(uint32_t /*nIndex*/, const std::wstring& /*strPath*/)
{
	// 彻底去 COM 后不再从 Windows 属性系统读取元数据
	return false;
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilderInternals MP3 scan (threaded)

bool CLibraryBuilderInternals::ReadMP3Frames(uint32_t nIndex, HANDLE hFile)
{
	SetFilePointer( hFile, 0, NULL, FILE_BEGIN );

	auto_ptr< CXMLElement > pXML( new CXMLElement( NULL, L"audio" ) );

	if ( ! ScanMP3Frame( pXML.get(), hFile, 0 ) )
		return false;

	LibraryBuilder.SubmitMetadata( nIndex, CSchema::uriAudio, pXML.release() );
	return true;
}

//
// Refer to this doc: http://www.mp3-tech.org/programmer/frame_header.html
//
bool CLibraryBuilderInternals::ScanMP3Frame(CXMLElement* pXML, HANDLE hFile, uint32_t nIgnore)
{
	// Bitrate index
	static uint32_t nBitrateTable[16][5] =
	{
		// L1 - Layer I
		// L2 - Layer II
		// L3 - Layer III
		// V1 - MPEG Version 1
		// V2 - MPEG Version 2 and Version 2.5

		// Row data:
		// V1,L1	V1,L2	V1,L3  	V2,L1	V2, L2 & L3
		// The first row with zeros is for "free" bitrate (the constant bitrate not higher than value)
		{ 0, 0, 0, 0, 0 },				{ 32, 32, 32, 32, 8 },		{ 64, 48, 40, 48, 16 },
		{ 96, 56, 48, 56, 24 },			{ 128, 64, 56, 64, 32 },	{ 160, 80, 64, 80, 40 },
		{ 192, 96, 80, 96, 48 },		{ 224, 112, 96, 112, 56 },	{ 256, 128, 112, 128, 64 },
		{ 288, 160, 128, 144, 80 },		{ 320, 192, 160, 160, 96 },	{ 352, 224, 192, 176, 112 },
		{ 384, 256, 224, 192, 128 },	{ 416, 320, 256, 224, 144 },{ 448, 384, 320, 256, 160 },
		{ 0, 0, 0, 0, 0 }
		// The last row with zeros is for "bad" bitrate (no value)
	};

	// Sampling rate frequency index
	static uint32_t nFrequencyTable[4][4] =
	{
		// Row data:
		// MPEG1	?	MPEG2  	MPEG2.5
		{ 11025, 0, 22050, 44100 },
		{ 12000, 0,  24000, 48000 },
		{ 8000, 0, 16000, 32000 },
		{ 0, 0, 0, 0 }
	};

	static const int32_t nChannelTable[4]	= { 2, 2, 2, 1 };
	static const std::wstring strSoundType[4]=
	{
		L"Stereo",
		L"Joint Stereo",
		L"Dual Channel",
		L"Single Channel"
	};

	uint8_t nLayer					= 0;
	bool bVariable				= false;
	int64_t nTotalBitrate		= 0;
	uint32_t nBaseBitrate			= 0;
	uint32_t nBaseFrequency		= 0;
	int32_t nBaseChannel			= 0;
	std::wstring strBaseSoundType;
	uint32_t nFrameCount			= 0;
	uint32_t nFrameSize			= 0;
	uint32_t nHeader				= 0;

	uint32_t nRead;
	if ( ! ReadFile( hFile, &nHeader, 4, (LPDWORD)(LPDWORD)&nRead, NULL ) )
		return false;
	if ( nRead != 4 )
		return false;

	nHeader = swapEndianess( nHeader );

	for ( uint32_t nSeek = 0 ; bVariable || ( nFrameCount < 16 && nSeek < 4096 * 2  ) ; nSeek++ )
	{
		// "frame sync"
		// First 11 bits must have bit 1 for MPEG 2.5 extension
		// For other versions--first 12 bits

		if ( ( nHeader & 0xFFE00000 ) == 0xFFE00000 )
		{
			// Version: MPEG Audio version ID
			// 0: MPEG Version 2.5 (later extension of MPEG 2)
			// 1: reserved
			// 2: MPEG Version 2 (ISO/IEC 13818-3)
			// 3: MPEG Version 1 (ISO/IEC 11172-3)

			// We are taking 2 bits at position 20-21 (or 19-20 counting from 0)
			// hex 0x00180000 = binary 110000000000000000000
			uint8_t nVersion	= (uint8_t)( ( nHeader & 0x00180000 ) >> 19 );
			// Layer description:
			// 0: reserved
			// 1: L3
			// 2: L2
			// 3: L1
			nLayer			= (uint8_t)( ( nHeader & 0x00060000 ) >> 17 );	// 0110 0000 0000 0000 0000
			uint8_t nBitIndex	= (uint8_t)( ( nHeader & 0x0000F000 ) >> 12 );	//      1111 0000 0000 0000
			uint8_t nFreqIndex	= (uint8_t)( ( nHeader & 0x00000C00 ) >> 10 );	//           1100 0000 0000
			bool bPadding	= ( nHeader & 0x00000200 ) ? true : false;	//           0010 0000 0000
			uint8_t nChannels	= (uint8_t)( ( nHeader & 0x000000C0 ) >> 6 );	//                1100 0000
			bool bCopyRight = ( nHeader & 0x00000008 ) ? true: false;	//                     1000
			UNUSED_ALWAYS( bCopyRight );

			int32_t nBitColumn = 0;

			if ( nVersion == 3 )
			{
				if ( nLayer == 3 )
					nBitColumn = 0;
				else if ( nLayer == 2 )
					nBitColumn = 1;
				else if ( nLayer == 1 )
					nBitColumn = 2;
			}
			else
			{
				if ( nLayer == 3 )
					nBitColumn = 3;
				else
					nBitColumn = 4;
			}

			uint32_t nBitrate		= nBitrateTable[ nBitIndex ][ nBitColumn ] * 1000;
			uint32_t nFrequency	= nFrequencyTable[ nFreqIndex ][ nVersion ];

			if ( !nFrequency )
				return false;

			if ( nBaseBitrate )
			{
				if ( nBaseBitrate != nBitrate )
					bVariable = true;
			}
			else
			{
				nBaseBitrate	= nBitrate;
				nBaseFrequency	= nFrequency;
			}

			nBaseChannel = nChannelTable[nChannels];
			strBaseSoundType = strSoundType[nChannels];

			nFrameSize = ( nLayer == 3 ) ?
				( 12 * nBitrate / nFrequency + ( bPadding ? 1 : 0 ) ) * 4 :
				( 144 * nBitrate / nFrequency + ( bPadding ? 1 : 0 ) );

			if ( !nFrameSize )
				return false;

			// Skip frame when it has reserved layer
			if ( nLayer )
			{
				nTotalBitrate += nBitrate / 1000;
				nFrameCount++;
			}
			else if ( nFrameCount == 0 ) // reset base values if it was the first frame
			{
				nBaseBitrate = nBaseFrequency = 0;
			}

			if ( SetFilePointer( hFile, nFrameSize - 4, NULL, FILE_CURRENT ) == INVALID_SET_FILE_POINTER )
				break;
			if ( ! ReadFile( hFile, &nHeader, 4, (LPDWORD)(LPDWORD)&nRead, NULL ) )
				break;
			if ( nRead != 4 )
				break;
			nHeader = swapEndianess( nHeader );
		}
		else
		{
			nHeader <<= 8;
			if ( ! ReadFile( hFile, &nHeader, 1, (LPDWORD)(LPDWORD)&nRead, NULL ) )
				break;
			if ( nRead != 1 )
				break;
		}
	}

	if ( nFrameCount < 16 || !nFrameSize )
		return false;

	if ( bVariable )
	{
		nBaseBitrate = (uint32_t)( nTotalBitrate / nFrameCount ) * 1000;
	}
	else
	{
		uint32_t dwFilePosition	= SetFilePointer( hFile, 0, NULL, FILE_CURRENT );
		uint32_t dwFileSize		= GetFileSize( hFile, NULL );
		uint32_t dwMusicSize		= dwFileSize - dwFilePosition - nIgnore + 4;
		nFrameCount += ( dwMusicSize / nFrameSize ) - 1;
	}

	uint32_t nFrameTime	= ( nLayer == 3 ? 384 : 1152 ) * 100000 / nBaseFrequency;
	uint32_t nTotalTime	= (uint32_t)( (int64_t)nFrameCount * (int64_t)nFrameTime / 100000 );

	std::wstring strValue;

	strValue = bVariable ? std::format( L"{}~", nBaseBitrate / 1000 ) : std::format( L"{}", nBaseBitrate / 1000 );
	pXML->AddAttribute( L"bitrate", strValue.c_str() );

	strValue = std::format( L"{}",  nTotalTime  );
	pXML->AddAttribute( L"seconds", strValue.c_str() );

	strValue = std::format( L"{}",  nBaseFrequency  );
	pXML->AddAttribute( L"sampleRate", strValue.c_str() );

	strValue = std::format( L"{}",  nBaseChannel  );
	pXML->AddAttribute( L"channels", strValue.c_str() );

	pXML->AddAttribute( L"soundType", strBaseSoundType.c_str() );

	return true;
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilderInternals version information (threaded)

bool CLibraryBuilderInternals::ReadVersion(uint32_t nIndex, const wchar_t* pszPath)
{
	auto_ptr< CXMLElement > pXML( new CXMLElement( NULL, L"application" ) );
	if ( pXML.get() )
	{
		if ( uint32_t dwSize = GetFileVersionInfoSize( (wchar_t*)pszPath, (LPDWORD)&dwSize) )
		{
			pXML->AddAttribute( L"os", L"Windows" );

			auto_array< uint8_t > pBuffer( new uint8_t[ dwSize ] );
			if ( pBuffer.get() && GetFileVersionInfo( (wchar_t*)pszPath, NULL, dwSize, pBuffer.get() ) )
			{
				const uint32_t nLangId = GetBestLanguageId( pBuffer.get() );

				bool bOur = false;
				bOur |= CopyVersionField( pXML.get(), L"title", pBuffer.get(), L"ProductName", nLangId );
						CopyVersionField( pXML.get(), L"version", pBuffer.get(), L"ProductVersion", nLangId, true );
				bOur |= CopyVersionField( pXML.get(), L"fileDescription", pBuffer.get(), L"FileDescription", nLangId );
						CopyVersionField( pXML.get(), L"fileVersion", pBuffer.get(), L"FileVersion", nLangId, true );
				bOur |= CopyVersionField( pXML.get(), L"originalFileName", pBuffer.get(), L"OriginalFilename", nLangId );
				bOur |= CopyVersionField( pXML.get(), L"company", pBuffer.get(), L"CompanyName", nLangId );
				bOur |= CopyVersionField( pXML.get(), L"copyright", pBuffer.get(), L"LegalCopyright", nLangId );
				bOur |= CopyVersionField( pXML.get(), L"comments", pBuffer.get(), L"comments", nLangId );

				//LPCTSTR pszExt = PathFindExtension( pszPath );
				//if ( bOur && pszExt && _tcscmp( pszExt, L".exe" ) == 0 /*&& ValidateManifest( pszPath )*/ )
				//{
				//	// TODO: mark the file as validated OR otherwise submit corrupted OR delete metadata?
				//}
			}
		}
		LibraryBuilder.SubmitMetadata( nIndex, CSchema::uriApplication, pXML.release() );
	}
	return true;
}

// Return true if word "Shareaza" was found
bool CLibraryBuilderInternals::CopyVersionField(CXMLElement* pXML, const wchar_t* pszAttribute, uint8_t* pBuffer,
												const wchar_t* pszKey, uint32_t nLangId, bool bCommaToDot)
{
	std::wstring strValue = GetVersionKey( pBuffer, pszKey, nLangId );

	if ( strValue.empty() )
		return false;

	if ( bCommaToDot )
	{
		/* Replace */ for ( size_t rpos = 0; ( rpos = strValue.find(  L", ", rpos ) ) != std::wstring::npos; ) { strValue.replace( rpos, wcslen(  L", " ),  L"."  ); rpos += wcslen(  L"."  ); };
	}

	pXML->AddAttribute( pszAttribute, strValue.c_str() );

	int32_t nPos = strValue.find(  L"Shareaza"  );
	bool bOurProduct = false;
	if ( nPos != -1 )
	{
		bool bStartOk = nPos == 0, bEndOk = strValue.length() == nPos + 8;
		if ( !bStartOk && strValue[  nPos - 1  ] == ' ' )
		{
			bStartOk = true;
		}
		if ( !bEndOk && strValue.length() > nPos + 8 && strValue[  nPos + 8  ] != ' ' )
		{
			// ShareazaPlus etc.
		}
		else
			bEndOk = true;

		bOurProduct = bStartOk && bEndOk;
	}

	return bOurProduct;
}

std::wstring CLibraryBuilderInternals::GetVersionKey(uint8_t* pBuffer, const wchar_t* pszKey, uint32_t nLangId)
{
	std::wstring strKey;
	strKey = std::format( L"\\StringFileInfo\\{:04x}{:04x}\\",  nLangId & 0x0000FFFF,  ( nLangId & 0xFFFF0000 ) >> 16  );
	strKey += pszKey;

	uint8_t* pValue = NULL;
	uint32_t dwSize = 0;

	if ( ! VerQueryValue( pBuffer, (wchar_t*)strKey.c_str(), (void**)&pValue, (UINT*)&dwSize ) )
		return std::wstring();

	std::wstring strValue = (const wchar_t*)pValue;
	return strValue.erase( 0, strValue.find_first_not_of( L" \t\r\n" ) ), strValue.erase( strValue.find_last_not_of( L" \t\r\n" ) + 1 );
}

uint32_t CLibraryBuilderInternals::GetBestLanguageId(LPVOID pBuffer)
{
	uint32_t nLangCode = 0;
	UINT nLength = 0;
	LPVOID	pTranslation = NULL;

	VerQueryValue( pBuffer, L"\\VarFileInfo\\Translation", &pTranslation, &nLength );

	if ( pTranslation == NULL ) // No Translation block is available
	{
		VerQueryValue( pBuffer, L"\\StringFileInfo\\", &pTranslation, &nLength );
		if ( pTranslation != NULL )
		{
			wchar_t* pLanguage = (wchar_t*)pTranslation + 3;
			if ( wcslen( pLanguage ) != 8 )
				return 0;
			else
			{
				uint32_t nSublang = 0;
				// Read the langid just after StringFileInfo block
				swscanf_s( pLanguage, L"%4lx%4lx", &nLangCode, &nSublang );
				nLangCode += ( nSublang << 16 );
				return nLangCode;
			}
		}
		else
			return 0;
	}
	// ToDo: get LANGID of the Shareaza user interface
	if ( !GetLanguageId( pTranslation, nLength, GetUserDefaultLangID(), nLangCode, false ) )
	{
		if ( !GetLanguageId( pTranslation, nLength, GetSystemDefaultLangID(), nLangCode, true ) )
		{
			if ( !GetLanguageId( pTranslation, nLength, MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL), nLangCode, true ) )
			{
				if ( !GetLanguageId( pTranslation, nLength, MAKELANGID(LANG_ENGLISH, SUBLANG_NEUTRAL), nLangCode, true ) )
					nLangCode = *(uint32_t*)pTranslation; // Use the first one
			}
		}
	}
	return nLangCode;
}

bool CLibraryBuilderInternals::GetLanguageId(LPVOID pBuffer, UINT nSize, uint16_t nLangId, uint32_t &nId, bool bOnlyPrimary)
{
	LPWORD pData = NULL;
	for ( pData = (LPWORD)pBuffer ; (LPBYTE)pData < ( (LPBYTE)pBuffer ) + nSize ; pData += 2 )
	{
		if ( *pData == nLangId )
		{
			nId = *(uint32_t*)pData;
			return true;
		}
	}

	if ( !bOnlyPrimary )
		return false;

	for ( pData = (LPWORD)pBuffer ; (LPBYTE)pData < ( (LPBYTE)pBuffer ) + nSize ; pData += 2 )
	{
		if ( ( *pData & 0x00FF ) == ( nLangId & 0x00FF ) )
		{
			nId = *(uint32_t*)pData;
			return true;
		}
	}

	return false;
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilderInternals Shareaza product validation (threaded)
bool CLibraryBuilderInternals::ValidateManifest(const wchar_t* pszPath)
{
	HMODULE hExe = LoadLibrary( pszPath );
	if ( hExe == NULL )
		return false;

	HRSRC hRes = FindResource( hExe, MAKEINTRESOURCE(1), RT_MANIFEST );
	if ( hRes == NULL )
	{
		FreeLibrary( hExe );
		return false;
	}

	HGLOBAL hGlobal = LoadResource( hExe, hRes );
	if ( hGlobal == NULL )
	{
		FreeLibrary( hExe );
		return false;
	}

	uint32_t nLength = SizeofResource( hExe, hRes );
	const char* pData = (const char*)LockResource( hGlobal );
	if ( pData == NULL )
	{
		FreeResource( hGlobal );
		FreeLibrary( hExe );
		return false;
	}

	std::wstring strData( (const char*)pData, (const char*)pData + nLength );
	UnlockResource( hGlobal );

	bool bValid = false;
	if ( strData.length() )
	{
		//CXMLElement* pElement = CXMLElement::FromString( (LPCTSTR)strData );
		//// Perform validation here

		//delete pElement;
		bValid = true;
	}

	FreeResource( hGlobal );
	FreeLibrary( hExe );

	return bValid;
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilderInternals MSI (threaded)

bool CLibraryBuilderInternals::ReadMSI(uint32_t nIndex, const wchar_t* pszPath)
{
	PMSIHANDLE hSummaryInfo;

	int32_t nError = MsiGetSummaryInformation( NULL, pszPath, 0, &hSummaryInfo );

	if ( nError == ERROR_INSTALL_PACKAGE_INVALID )
		return LibraryBuilder.SubmitCorrupted( nIndex );
	else if ( nError != ERROR_SUCCESS )
		return false;

	auto_ptr< CXMLElement > pXML( new CXMLElement( NULL, L"application" ) );

	pXML->AddAttribute( L"os", L"Windows" );

	std::wstring strSubject;
	std::wstring str = GetSummaryField( hSummaryInfo, PID_TITLE );
	if ( str.empty() || str == L"Installation Database" )
	{
		str = GetSummaryField( hSummaryInfo, PID_SUBJECT );
	}
	else
	{
		strSubject = GetSummaryField( hSummaryInfo, PID_SUBJECT );
		if ( strSubject != str )
			pXML->AddAttribute( L"fileDescription", strSubject.c_str() );
	}

	pXML->AddAttribute( L"title", str.c_str() );
	pXML->AddAttribute( L"company", GetSummaryField( hSummaryInfo, PID_AUTHOR ).c_str() );

	str = GetSummaryField( hSummaryInfo, PID_KEYWORDS );
	if ( str.find(  L"Installer,MSI,Database"  ) == std::wstring::npos  )
	{
		pXML->AddAttribute( L"keywords", str.c_str() );
	}

	str = GetSummaryField( hSummaryInfo, PID_COMMENTS );
	if ( str != strSubject )
	{
		pXML->AddAttribute( L"releaseNotes", str.c_str() );
	}

	LibraryBuilder.SubmitMetadata( nIndex, CSchema::uriApplication, pXML.release() );
	return true;
}

std::wstring CLibraryBuilderInternals::GetSummaryField(MSIHANDLE hSummaryInfo, UINT nProperty)
{
	std::wstring strValue;
	UINT nPropType = VT_LPSTR;
	uint32_t dwSize = 0;

	if ( MsiSummaryInfoGetProperty( hSummaryInfo, nProperty, &nPropType,
		0, NULL, L"", (LPDWORD)&dwSize ) == ERROR_MORE_DATA )
	{
		dwSize++;
		MsiSummaryInfoGetProperty( hSummaryInfo, nProperty, &nPropType,
			0, NULL, ( strValue.resize( (std::max)( size_t( dwSize ), strValue.size() ) ), &strValue[0] ), (LPDWORD)&dwSize );
		strValue.resize( wcslen( strValue.c_str() ) );
	}

	return strValue;
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilderInternals FLV

#pragma pack( push, 1 )

typedef uint8_t UI8;

typedef uint16_t UI16;			// big-endian

typedef struct
{
	uint8_t b1;
	uint8_t b2;
	uint8_t b3;
} UI24;						// big-endian

typedef uint32_t UI32;			// big-endian

typedef QWORD UI64;			// big-endian

// big-endian -> little-endian
#define GetUI16(x) (_byteswap_ushort(x))
#define GetUI24(x) ( ((uint32_t)((x).b1) << 16) & 0x00ff0000 | ((uint32_t)((x).b2) << 8) & 0x0000ff00 | (uint32_t)((x).b3) & 0x000000ff )
#define GetUI32(x) (_byteswap_ulong(x))
#define GetUI64(x) (_byteswap_uint64(x))


typedef struct
{
	UI8 Signature1;			// Signature byte always 'F' (0x46)
	UI8 Signature2;			// Signature byte always 'L' (0x4C)
	UI8 Signature3;			// Signature byte always 'V' (0x56)
	UI8 Version;			// File version (for example, 0x01 for FLV version 1)
	UI8 TypeFlags;			// [5] Must be 0
							// [1] Audio tags are present
							// [1] Must be 0
							// [1] Video tags are present
	UI32 DataOffset;		// Offset in bytes from start of file to start of body (that is, size of header)
} FLV_HEADER;

#define FLV_AUDIO			0x04
#define FLV_VIDEO			0x01

typedef struct
{
	UI8 TagType;			// Type of this tag. Values are: 8 - audio, 9 - video, 18 - script data, all others - reserved
	UI24 DataSize;			// Length of the data in the Data field
	UI24 Timestamp;			// Time in milliseconds at which the data in this tag applies. This value is relative to the first tag in the FLV file, which always has a timestamp of 0.
	UI8 TimestampExtended;	// Extension of the Timestamp field to form a SI32 value. This field represents the upper 8 bits, while the previous Timestamp field represents the lower 24 bits of the time in milliseconds.
	UI24 StreamID;			// Always 0
	// AUDIODATA			If TagType == 8
	// VIDEODATA			If TagType == 9
	// SCRIPTDATAOBJECT		If TagType == 18
} FLVTAG_HEADER;

#define FLVTAG_AUDIO		0x08
#define FLVTAG_VIDEO		0x09
#define FLVTAG_SCRIPT		0x12

#define FLVDATA_DOUBLE			0	// Number type
#define FLVDATA_BOOL			1	// Boolean type
#define FLVDATA_STRING			2	// String type
#define FLVDATA_OBJECT			3	// Object type
#define FLVDATA_CLIP			4	// MovieClip type
#define FLVDATA_NULL			5	// Null type
#define FLVDATA_UDEFIED			6	// Undefined type
#define FLVDATA_REFERENCE		7	// Reference type
#define FLVDATA_EMCA_ARRAY		8	// ECMA array type
#define FLVDATA_END				9	// End marker
#define FLVDATA_STRICT_ARRAY	10	// Strict array type
#define FLVDATA_DATE			11	// Date type
#define FLVDATA_LONG_STRING		12	// Long string type

#pragma pack( pop )

bool CLibraryBuilderInternals::ReadFLVVariable(HANDLE hFile, uint32_t& nRemaning, CFlvValue& varData, CXMLElement* pXML)
{
	uint32_t nRead;

	UI8 Type;
	if ( nRemaning < sizeof( Type ) )
		return false;
	if ( ! ReadFile( hFile, &Type, sizeof( Type ), (LPDWORD)&nRead, NULL ) || nRead != sizeof( Type ) )
		return false;
	nRemaning -= sizeof( Type );

	switch ( Type )
	{
	case FLVDATA_DOUBLE:
		{
			double dData;
			if ( ! ReadFLVDouble( hFile, nRemaning, dData ) )
				return false;
			varData.SetDouble( dData );
			return true;
		}

	case FLVDATA_BOOL:
		{
			bool bData;
			if ( ! ReadFLVBool( hFile, nRemaning, bData ) )
				return false;
			varData.SetBool( bData );
			return true;
		}

	case FLVDATA_EMCA_ARRAY:
		return ReadFLVEMCA( hFile, nRemaning, pXML );

	case FLVDATA_STRING:
		{
			std::string strString;
			if ( ! ReadFLVString( hFile, nRemaning, FALSE, strString ) )
				return false;
			varData.SetString( std::wstring( CA2W( strString.c_str() ) ) );
			return true;
		}

	case FLVDATA_LONG_STRING:
		{
			std::string strString;
			if ( ! ReadFLVString( hFile, nRemaning, TRUE, strString ) )
				return false;
			varData.SetString( std::wstring( CA2W( strString.c_str() ) ) );
			return true;
		}

	default:
		TRACE( "FLV variable: Unknown type %d\n", Type );
	}

	// Unknown type
	return true;
}

bool CLibraryBuilderInternals::ReadFLVDouble(HANDLE hFile, uint32_t& nRemaning, double& dValue)
{
	uint32_t nRead;

	UI64 d;
	if ( nRemaning < sizeof( d ) )
		return false;
	if ( ! ReadFile( hFile, &d, sizeof( d ), (LPDWORD)&nRead, NULL ) || nRead != sizeof( d ) )
		return false;
	nRemaning -= sizeof( d );
	*((QWORD*)&dValue) = GetUI64( d );
	return true;
}

bool CLibraryBuilderInternals::ReadFLVBool(HANDLE hFile, uint32_t& nRemaning, bool& bValue)
{
	uint32_t nRead;

	UI8 d;
	if ( nRemaning < sizeof( d ) )
		return false;
	if ( ! ReadFile( hFile, &d, sizeof( d ), (LPDWORD)&nRead, NULL ) || nRead != sizeof( d ) )
		return false;
	nRemaning -= sizeof( d );
	bValue = ( d != 0 );
	return true;
}

bool CLibraryBuilderInternals::ReadFLVString(HANDLE hFile, uint32_t& nRemaning, BOOL bLong, std::string& strValue)
{
	uint32_t nRead;

	uint32_t nStringSize;
	if ( bLong )
	{
		UI32 StringSize;
		if ( nRemaning < sizeof( StringSize ) )
			return false;
		if ( ! ReadFile( hFile, &StringSize, sizeof( StringSize ), (LPDWORD)&nRead, NULL ) || nRead != sizeof( StringSize ) )
			return false;
		nRemaning -= sizeof( StringSize );
		nStringSize = GetUI32( StringSize );
	}
	else
	{
		UI16 StringSize;
		if ( nRemaning < sizeof( StringSize ) )
			return false;
		if ( ! ReadFile( hFile, &StringSize, sizeof( StringSize ), (LPDWORD)&nRead, NULL ) || nRead != sizeof( StringSize ) )
			return false;
		nRemaning -= sizeof( StringSize );
		nStringSize = GetUI16( StringSize );
	}

	if ( nRemaning < nStringSize )
		return false;
	BOOL bResult = ReadFile( hFile, ( strValue.resize( (std::max)( size_t( nStringSize ), strValue.size() ) ), &strValue[0] ), nStringSize, (LPDWORD)&nRead, NULL );
	strValue.resize( nStringSize );
	if ( ! bResult || nRead != nStringSize )
		return false;
	nRemaning -= nStringSize;

	return true;
}

bool CLibraryBuilderInternals::ReadFLVEMCA(HANDLE hFile, uint32_t& nRemaning, CXMLElement* pXML)
{
	uint32_t nRead;

	UI32 Fields;
	if ( nRemaning < sizeof( Fields ) )
		return false;
	if ( ! ReadFile( hFile, &Fields, sizeof( Fields ), (LPDWORD)&nRead, NULL ) || nRead != sizeof( Fields ) )
		return false;
	nRemaning -= sizeof( Fields );
	uint32_t nFields = GetUI32( Fields );

	TRACE( "FLV found EMCA with %u variable(s).\n", nFields );

	// String-value pairs
	for ( uint32_t i = 0; i < nFields; ++ i )
	{
		std::string strName;
		if ( ! ReadFLVString( hFile, nRemaning, FALSE, strName ) )
			return false;

		CFlvValue varValue;
		if ( ! ReadFLVVariable( hFile, nRemaning, varValue ) )
			return false;

#ifdef _DEBUG
		TRACE( "FLV EMCA %2u : %ls = \"%ls\"\n", i + 1, strName.c_str(), varValue.ToString().c_str() );
#endif

		if ( pXML )
		{
			uint32_t nUInt;
			double fDouble;

			if ( _stricmp( strName.c_str(), "width" ) == 0 )
			{
				if ( varValue.ToUInt32( nUInt ) )
				{
					std::wstring strItem;
					strItem = std::format( L"{}",  nUInt  );
					pXML->AddAttribute( L"width", strItem.c_str() );
				}
			}
			else if ( _stricmp( strName.c_str(), "height" ) == 0 )
			{
				if ( varValue.ToUInt32( nUInt ) )
				{
					std::wstring strItem;
					strItem = std::format( L"{}",  nUInt  );
					pXML->AddAttribute( L"height", strItem.c_str() );
				}
			}
			else if ( _stricmp( strName.c_str(), "duration" ) == 0 )
			{
				if ( pXML->GetName() == L"video" )
				{
					if ( varValue.ToDouble( fDouble ) )
					{
						std::wstring strItem;
						strItem = std::format( L"{:.3f}",  fDouble / 60  );
						pXML->AddAttribute( L"minutes", strItem.c_str() );
					}
				}
				else
				{
					if ( varValue.ToUInt32( nUInt ) )
					{
						std::wstring strItem;
						strItem = std::format( L"{}",  nUInt  );
						pXML->AddAttribute( L"seconds", strItem.c_str() );
					}
				}
			}
			else if ( _stricmp( strName.c_str(), "framerate" ) == 0 )
			{
				if ( varValue.ToDouble( fDouble ) )
				{
					std::wstring strItem;
					strItem = std::format( L"{:.2f}",  fDouble  );
					pXML->AddAttribute( L"frameRate", strItem.c_str() );
				}
			}
		}
	}

	return true;
}

bool CLibraryBuilderInternals::ReadFLV(uint32_t nIndex, HANDLE hFile)
{
	BOOL bMetadata = FALSE;

	uint32_t nRead;

	if ( SetFilePointer( hFile, 0, NULL, FILE_BEGIN ) == INVALID_SET_FILE_POINTER )
		return false;

	FLV_HEADER header;
	if ( ! ReadFile( hFile, &header, sizeof( header ), (LPDWORD)&nRead, NULL ) || nRead != sizeof( header ) )
		return false;
	if ( header.Signature1 != 'F' || header.Signature2 != 'L' || header.Signature3 != 'V' || header.DataOffset < sizeof( header ) )
		return false;
	TRACE( "FLV version: %d\n", header.Version );
	uint32_t nDataOffset = GetUI32( header.DataOffset );
	if ( SetFilePointer( hFile, nDataOffset, NULL, FILE_BEGIN ) == INVALID_SET_FILE_POINTER )
		return false;
	if ( ( header.TypeFlags & ( FLV_AUDIO | FLV_VIDEO ) ) == 0 )
	{
		// Not interested
		TRACE( "FLV without Video or Audio streams.\n" );
		return true;
	}
	const bool bVideo = ( header.TypeFlags & FLV_VIDEO );

	CAutoPtr< CXMLElement > pXML( new CXMLElement( NULL, bVideo ? L"video" : L"audio" ) );
	if ( ! pXML )
		// Out of memory
		return false;

	uint32_t nLastTagSize = 0;
	uint32_t nTags = 0;
	for ( ; ! bMetadata ; ++nTags )
	{
		UI32 PreviousTagSize;
		if ( ! ReadFile( hFile, &PreviousTagSize, sizeof( PreviousTagSize ), (LPDWORD)&nRead, NULL ) || nRead != sizeof( PreviousTagSize ) )
			return false;
		uint32_t nPreviousTagSize = GetUI32( PreviousTagSize );
		if ( nPreviousTagSize != nLastTagSize )
		{
			TRACE( "FLV wrong last tag size.\n" );
			return false;
		}

		FLVTAG_HEADER tag_header;
		if ( ! ReadFile( hFile, &tag_header, sizeof( tag_header ), (LPDWORD)&nRead, NULL ) )
			return false;
		if ( nRead == 0 )
			// EOF
			break;
		if ( nRead != sizeof( tag_header ) )
			return false;

		uint32_t nDataSize = GetUI24( tag_header.DataSize );
		const uint32_t nNextTagPosition = SetFilePointer( hFile, 0, NULL, FILE_CURRENT ) + nDataSize;
		nLastTagSize = nDataSize + sizeof( tag_header );

		if ( tag_header.TagType == FLVTAG_SCRIPT )
		{
			TRACE( "FLV found script tag.\n" );

			for ( uint32_t nRemaning = nDataSize; nRemaning > 3; )	// Except last SCRIPTDATAOBJECTEND(UI24) == 0x000009
			{
				CFlvValue var;
				if ( ! ReadFLVVariable( hFile, nRemaning, var, pXML ) )
					return false;

				if ( var.StringEquals( L"onMetaData" ) )
				{
					bMetadata = TRUE;
				}
				else if ( bMetadata )
					break;
			}
		}

		SetFilePointer( hFile, nNextTagPosition, NULL, FILE_BEGIN );
	}

	TRACE( "FLV processed tags: %lu. Metadata found: %s.\n", nTags, bMetadata ? "yes" : "no" );

	if ( bMetadata )
	{
		pXML->AddAttribute( L"codec", L"FLV" );

		LibraryBuilder.SubmitMetadata( nIndex, bVideo ? CSchema::uriVideo : CSchema::uriAudio, pXML.Detach() );
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilderInternals ASF (threaded)

static const CLSID asfHeader1 =
{ 0x75B22630, 0x668E, 0x11CF, { 0xA6, 0xD9, 0x00, 0xAA, 0x00, 0x62, 0xCE, 0x6C } };

static const CLSID asfContent1 =
{ 0x75B22633, 0x668E, 0x11CF, { 0xA6, 0xD9, 0x00, 0xAA, 0x00, 0x62, 0xCE, 0x6C } };

static const CLSID asfProperties1 =	// ???
{ 0x8CABDCA1, 0xA947, 0x11CF, { 0x8E, 0xE4, 0x00, 0xC0, 0x0C, 0x20, 0x53, 0x65 } };

static const CLSID asfStream1 =
{ 0xB7DC0791, 0xA9B7, 0x11CF, { 0x8E, 0xE6, 0x00, 0xC0, 0x0C, 0x20, 0x53, 0x65 } };

static const CLSID asfVideo1 =
{ 0xBC19EFC0, 0x5B4D, 0x11CF, { 0xA8, 0xFD, 0x00, 0x80, 0x5F, 0x5C, 0x44, 0x2B } };

static const CLSID asfData1 =
{ 0x75b22636, 0x668e, 0x11cf, { 0xa6, 0xd9, 0x00, 0xaa, 0x00, 0x62, 0xce, 0x6c } };

// {D6E229D1-35DA-11d1-9034-00A0C90349BE}
static const CLSID asfHeader2 =
{ 0xD6E229D1, 0x35DA, 0x11d1, { 0x90, 0x34, 0x00, 0xA0, 0xC9, 0x03, 0x49, 0xBE } };

// {D6E229D2-35DA-11d1-9034-00A0C90349BE}
static const CLSID asfData2 =
{ 0xD6E229D2, 0x35DA, 0x11d1, { 0x90, 0x34, 0x00, 0xA0, 0xC9, 0x03, 0x49, 0xBE } };

// {D6E229D0-35DA-11d1-9034-00A0C90349BE}
static const CLSID asfProperties2 =
{ 0xD6E229D0, 0x35DA, 0x11d1, { 0x90, 0x34, 0x00, 0xA0, 0xC9, 0x03, 0x49, 0xBE } };

// {D6E229D4-35DA-11d1-9034-00A0C90349BE}
static const CLSID asfStream2 =
{ 0xD6E229D4, 0x35DA, 0x11d1, { 0x90, 0x34, 0x00, 0xA0, 0xC9, 0x03, 0x49, 0xBE } };

// {D6E229D5-35DA-11d1-9034-00A0C90349BE}
static const CLSID asfContent2 =
{ 0xD6E229D5, 0x35DA, 0x11d1, { 0x90, 0x34, 0x00, 0xA0, 0xC9, 0x03, 0x49, 0xBE } };

// {D6E229E2-35DA-11d1-9034-00A0C90349BE}
static const CLSID asfAudio2 =
{ 0xD6E229E2, 0x35DA, 0x11d1, { 0x90, 0x34, 0x00, 0xA0, 0xC9, 0x03, 0x49, 0xBE } };

// {D6E229E3-35DA-11d1-9034-00A0C90349BE}
static const CLSID asfVideo2 =
{ 0xD6E229E3, 0x35DA, 0x11d1, { 0x90, 0x34, 0x00, 0xA0, 0xC9, 0x03, 0x49, 0xBE } };

// {2211B3FB-BD23-11D2-B4B7-00A0C955FC6E}
static const CLSID asfDRM1 =
{ 0x2211B3FB, 0xBD23, 0x11D2, { 0xB4, 0xB7, 0x00, 0xA0, 0xC9, 0x55, 0xFC, 0x6E } };

// {1EFB1A30-0B62-11D0-A39B-00A0C90348F6}
static const CLSID asfDRM2 =
{ 0x1EFB1A30, 0x0B62, 0x11D0, { 0xA3, 0x9B, 0x00, 0xA0, 0xC9, 0x03, 0x48, 0xF6 } };

bool CLibraryBuilderInternals::ReadASF(uint32_t nIndex, HANDLE hFile)
{
	QWORD nSize;
	uint32_t nRead;
	GUID pGUID;

	SetFilePointer( hFile, 0, NULL, FILE_BEGIN );
	if ( ! ReadFile( hFile, &pGUID, sizeof(pGUID), (LPDWORD)&nRead, NULL ) )
		return false;
	if ( nRead != sizeof(pGUID) || ( pGUID != asfHeader1 && pGUID != asfHeader2 ) )
		return false;
	if ( ! ReadFile( hFile, &nSize, sizeof(nSize), (LPDWORD)&nRead, NULL ) )
		return false;
	if ( nRead != sizeof(nSize) )
		return false;

	if ( pGUID == asfHeader1 )
		SetFilePointer( hFile, 6, NULL, FILE_CURRENT );

	std::wstring strTitle, strAuthor, strCopyright, strDescription, strRating;
	uint32_t nBitrate = 0, nVideoWidth = 0, nVideoHeight = 0;
	QWORD nContentLength = 0;
	bool bVideo = false;
	bool bDRM = false;

	for ( ;; )
	{
		uint32_t dwPosition = SetFilePointer( hFile, 0, NULL, FILE_CURRENT );

		if ( ! ReadFile( hFile, &pGUID, sizeof(pGUID), (LPDWORD)&nRead, NULL ) )
			break;
		if ( nRead != sizeof(pGUID) )
			break;
		if ( ! ReadFile( hFile, &nSize, sizeof(nSize), (LPDWORD)&nRead, NULL ) )
			break;
		if ( nRead != sizeof(nSize) || nSize >= 0x80000000 )
			break;

		if ( pGUID == asfProperties1 )
		{
			SetFilePointer( hFile, 48, NULL, FILE_CURRENT );
			if ( ! ReadFile( hFile, &nContentLength, sizeof(nContentLength), (LPDWORD)&nRead, NULL ) )
				return false;
			if ( nRead != sizeof(nContentLength) )
				return false;
		}
		else if ( pGUID == asfProperties2 )
		{
			SetFilePointer( hFile, 40, NULL, FILE_CURRENT );
			if ( ! ReadFile( hFile, &nContentLength, sizeof(nContentLength), (LPDWORD)&nRead, NULL ) )
				return false;
			if ( nRead != sizeof(nContentLength) )
				return false;
			SetFilePointer( hFile, 8, NULL, FILE_CURRENT );
			if ( ! ReadFile( hFile, &nBitrate, sizeof(nBitrate), (LPDWORD)&nRead, NULL ) )
				return false;
			if ( nRead != sizeof(nBitrate) )
				return false;
		}
		else if ( pGUID == asfStream1 )
		{
			if ( ! ReadFile( hFile, &pGUID, sizeof(pGUID), (LPDWORD)&nRead, NULL ) )
				return false;
			if ( nRead != sizeof(pGUID) )
				return false;

			if ( pGUID == asfVideo1 )
			{
				bVideo = true;
				SetFilePointer( hFile, 38, NULL, FILE_CURRENT );
				if ( ! ReadFile( hFile, &nVideoWidth, sizeof(nVideoWidth), (LPDWORD)&nRead, NULL ) )
					return false;
				if ( nRead != sizeof(nVideoWidth) )
					return false;
				if ( ! ReadFile( hFile, &nVideoHeight, sizeof(nVideoHeight), (LPDWORD)&nRead, NULL ) )
					return false;
				if ( nRead != sizeof(nVideoHeight) )
					return false;
			}
		}
		else if ( pGUID == asfStream2 )
		{
			if ( ! ReadFile( hFile, &pGUID, sizeof(pGUID), (LPDWORD)&nRead, NULL ) )
				return false;
			if ( nRead != sizeof(pGUID) )
				return false;

			if ( pGUID == asfVideo2 )
			{
				bVideo = true;
				/*
				SetFilePointer( hFile, 68, NULL, FILE_CURRENT );
				ReadFile( hFile, &nVideoWidth, sizeof(nVideoWidth), (LPDWORD)&nRead, NULL );
				if ( nRead != sizeof(nVideoWidth) ) return false;
				nVideoHeight = nVideoWidth >> 16;
				nVideoWidth &= 0xFFFF;
				*/
			}
		}
		else if ( pGUID == asfContent1 )
		{
			uint16_t nStrLen[5];
			if ( ! ReadFile( hFile, nStrLen, sizeof(nStrLen), (LPDWORD)&nRead, NULL ) )
				return false;
			if ( nRead != sizeof(nStrLen) )
				break;

			for ( int32_t nStr = 0 ; nStr < 5 ; nStr++ )
			{
				if ( !nStrLen[ nStr ] || nStrLen[ nStr ] & 1 )
					continue;
				auto_array< wchar_t > pStr( new wchar_t[ nStrLen[ nStr ] / 2 ] );
				if ( ! ReadFile( hFile, pStr.get(), nStrLen[ nStr ], (LPDWORD)&nRead, NULL ) )
					return false;
				if ( nRead != nStrLen[ nStr ] )
					return false;
				pStr[ nStrLen[ nStr ] / 2 - 1 ] = 0;

				switch ( nStr )
				{
				case 0:
					strTitle = pStr.get();
					break;
				case 1:
					strAuthor = pStr.get();
					break;
				case 2:
					strCopyright = pStr.get();
					break;
				case 3:
					strDescription = pStr.get();
					break;
				case 4:
					strRating = pStr.get();
					break;
				}
			}
		}
		else if ( pGUID == asfContent2 )
		{
			uint16_t nCount;
			if ( ! ReadFile( hFile, &nCount, sizeof(nCount), (LPDWORD)&nRead, NULL ) )
				return false;
			if ( nRead != sizeof(nCount) )
				break;

			while ( nCount-- )
			{
				uint16_t nLanguageID, nStreamID, nNameLen, nValueLen;
				uint8_t nFieldType;

				if ( ! ReadFile( hFile, &nFieldType, sizeof(nFieldType), (LPDWORD)&nRead, NULL ) )
					return false;
				if ( nRead != sizeof(nFieldType) )
					return false;
				if ( ! ReadFile( hFile, &nLanguageID, sizeof(nLanguageID), (LPDWORD)&nRead, NULL ) )
					return false;
				if ( nRead != sizeof(nLanguageID) )
					return false;
				if ( ! ReadFile( hFile, &nStreamID, sizeof(nStreamID), (LPDWORD)&nRead, NULL ) )
					return false;
				if ( nRead != sizeof(nStreamID) )
					return false;
				if ( ! ReadFile( hFile, &nNameLen, sizeof(nNameLen), (LPDWORD)&nRead, NULL ) )
					return false;
				if ( nRead != sizeof(nNameLen) )
					return false;
				if ( ! ReadFile( hFile, &nValueLen, sizeof(nValueLen), (LPDWORD)&nRead, NULL ) )
					return false;
				if ( nRead != sizeof(nValueLen) )
					return false;

				auto_array< wchar_t > pStr1( new wchar_t[ nNameLen + 1 ] );
				if ( ! ReadFile( hFile, pStr1.get(), nNameLen * 2, (LPDWORD)&nRead, NULL ) )
					return false;
				if ( nRead != (uint32_t)nNameLen * 2 )
					return false;
				pStr1[ nNameLen ] = 0;

				auto_array< wchar_t > pStr2( new wchar_t[ nValueLen + 1 ] );
				if ( ! ReadFile( hFile, pStr2.get(), nValueLen * 2, (LPDWORD)&nRead, NULL ) )
					return false;
				if ( nRead != (uint32_t)nValueLen * 2 )
					return false;
				pStr2[ nValueLen ] = 0;

				switch ( nFieldType )
				{
				case 1:
					strAuthor = pStr2.get();
					break;
				case 2: case 20:
					strTitle = pStr2.get();
					break;
				case 3:
					strCopyright = pStr2.get();
					break;
				case 4:
					strDescription = pStr2.get();
					break;
				}
			}
		}
		else if ( pGUID == asfDRM1 || pGUID == asfDRM2 )
		{
			bDRM = true;
		}
		else if ( pGUID == asfData1 || pGUID == asfData2 )
		{
			break;
		}

		SetFilePointer( hFile, dwPosition + (uint32_t)nSize, NULL, FILE_BEGIN );
	}

	auto_ptr< CXMLElement > pXML( new CXMLElement(
		NULL, bVideo ? L"video" : L"audio" ) );
	std::wstring strItem;

	if ( strTitle.length() )
		pXML->AddAttribute( L"title", strTitle.c_str() );

	if ( strDescription.length() )
		pXML->AddAttribute( L"description", strDescription.c_str() );

	if ( bDRM )
		pXML->AddAttribute( L"drm", L"true" );

	if ( bVideo )
	{
		if ( strAuthor.length() )
			pXML->AddAttribute( L"producer", strAuthor.c_str() );

		if ( strRating.length() )
			pXML->AddAttribute( L"rating", strRating.c_str() );

		if ( nContentLength > 0 )
		{
			uint32_t nSeconds = (uint32_t)( nContentLength / 10000000 );
			strItem = std::format( L"{}.{}",  nSeconds / 60,  ( ( nSeconds % 60 ) * 10 / 60 )  );
			pXML->AddAttribute( L"minutes", strItem.c_str() );
		}

		if ( nVideoWidth > 0 && nVideoHeight > 0 )
		{
			strItem = std::format( L"{}",  nVideoWidth  );
			pXML->AddAttribute( L"width", strItem.c_str() );
			strItem = std::format( L"{}",  nVideoHeight  );
			pXML->AddAttribute( L"height", strItem.c_str() );
		}
	}
	else
	{
		if ( strAuthor.length() )
			pXML->AddAttribute( L"artist", strAuthor.c_str() );

		if ( nContentLength > 0 )
		{
			strItem = std::format( L"{}",  (uint32_t)( nContentLength / 10000000 )  );
			pXML->AddAttribute( L"seconds", strItem.c_str() );
		}

		if ( nBitrate > 0 )
		{
			strItem = std::format( L"{}",  nBitrate / 1000  );
			pXML->AddAttribute( L"bitrate", strItem.c_str() );
		}
	}

	pXML->AddAttribute( L"codec", L"WM" );

	LibraryBuilder.SubmitMetadata( nIndex,
		bVideo ? CSchema::uriVideo : CSchema::uriAudio, pXML.release() );
	return true;
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilderInternals MPEG (threaded)

bool CLibraryBuilderInternals::ReadMPEG(uint32_t nIndex, HANDLE hFile)
{
	SetFilePointer( hFile, 0, NULL, FILE_BEGIN );

	uint32_t nHeader = 0;

	uint32_t nSeek = 8192;
	for ( ; nSeek > 0 ; nSeek--, nHeader <<= 8 )
	{
		uint32_t nRead = 0;
		if ( ! ReadFile( hFile, &nHeader, 1, (LPDWORD)(LPDWORD)&nRead, NULL ) )
			return false;
		if ( nRead != 1 )
			return false;
		if ( nHeader == 0x000001B3 )
			break;
	}

	if ( !nSeek )
		return false;

	uint8_t nBuffer[7];

	if ( ! ReadFile( hFile, nBuffer, 7, (LPDWORD)&nHeader, NULL ) )
		return false;
	if ( nHeader != 7 )
		return false;

	auto_ptr< CXMLElement > pXML( new CXMLElement( NULL, L"video" ) );
	std::wstring strItem;

	uint32_t nWidth, nHeight;
	nWidth = ( (uint32_t)nBuffer[0] << 4 ) | (uint32_t)nBuffer[1] >> 4;
	nHeight = ( ( (uint32_t)nBuffer[1] & 0x0F ) << 8 ) | (uint32_t)nBuffer[2];

	strItem = std::format( L"{}",  nWidth  );
	pXML->AddAttribute( L"width", strItem.c_str() );
	strItem = std::format( L"{}",  nHeight  );
	pXML->AddAttribute( L"height", strItem.c_str() );
	pXML->AddAttribute( L"codec", L"MPEG" );

	const wchar_t* pszFPS[] = { L"23.976", L"24", L"25", L"29.97", L"30", L"50", L"59.94", L"60" };
	int32_t nFrameIndex = ( nBuffer[3] & 0x0F );

	if ( nFrameIndex >= 1 && nFrameIndex < 9 )
		pXML->AddAttribute( L"frameRate", pszFPS[ nFrameIndex - 1 ] );

	LibraryBuilder.SubmitMetadata( nIndex, CSchema::uriVideo, pXML.release() );
	return true;
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilderInternals OGG VORBIS (threaded)

bool CLibraryBuilderInternals::ReadOGG(uint32_t nIndex, HANDLE hFile)
{
	SetFilePointer( hFile, 0, NULL, FILE_BEGIN );

	uint32_t nDummy, nHeader = 0;
	if ( ! ReadFile( hFile, &nHeader, 4, (LPDWORD)&nDummy, NULL ) )
		return false;

	for ( uint32_t nSeek = 0 ; nSeek < 16384 ; nSeek++ )
	{
		if ( nHeader == 'SggO' )
			break;
		nHeader >>= 8;
		if ( ! ReadFile( hFile, (uint8_t*)&nHeader + 3, 1, (LPDWORD)&nDummy, NULL ) )
			break;
	}

	if ( nHeader != 'SggO' )
		return false;
	SetFilePointer( hFile, -4, NULL, FILE_CURRENT );

	uint32_t nOGG = 0;
	uint8_t* pOGG = ReadOGGPage( hFile, nOGG, 0x02, 0, 0x1E );

	if ( !pOGG )
		return false;

	uint8_t  nChannels		= pOGG[ 11 ];
	uint32_t nFrequency	= *(uint32_t*)&pOGG[12];
	uint32_t nBitrate		= *(uint32_t*)&pOGG[20];

	delete [] pOGG;
	uint8_t* prOGG = pOGG = ReadOGGPage( hFile, nOGG, 0x00, 1, 1+6+4+4 );

	if ( !pOGG )
		return false;

	pOGG += 1 + 6;
	nOGG -= 1 + 6;

	std::wstring strComment;

	if ( !ReadOGGString( pOGG, nOGG, strComment ) || nOGG < 4 )
	{
		delete[] pOGG;
		return false;
	}

	uint32_t nComments = *(uint32_t*)pOGG;
	pOGG += 4; nOGG -= 4;

	auto_ptr< CXMLElement > pXML( new CXMLElement( NULL, L"audio" ) );

	for ( ; nComments && nOGG > 4 ; nComments-- )
	{
		if ( !ReadOGGString( pOGG, nOGG, strComment ) )
			break;

		int32_t nEquals = strComment.find(  '='  );
		if ( nEquals <= 0 )
			continue;

		std::wstring strKey		= strComment.substr( 0,  nEquals  );
		std::wstring strValue	= strComment.substr( (std::min)( size_t(  nEquals + 1  ), strComment.size() ) );

		strKey.erase( 0, strKey.find_first_not_of( L" \t\r\n" ) ); strKey.erase( strKey.find_last_not_of( L" \t\r\n" ) + 1 );
		CharUpper( &strKey[0] );
		strKey.resize( wcslen( strKey.c_str() ) );

		// decode UTF-8 string
		int32_t nLength = strValue.length();
		auto_array< CHAR > pszDest( new CHAR[ nLength ] );
		for ( int32_t nLen = 0 ; nLen < nLength ; nLen++ )
			pszDest[ nLen ] = (CHAR)strValue[  nLen  ];
		strValue = UTF8Decode( pszDest.get(), nLength );
		strValue.erase( 0, strValue.find_first_not_of( L" \t\r\n" ) ), strValue.erase( strValue.find_last_not_of( L" \t\r\n" ) + 1 );

		if ( strValue.empty() )
			continue;

		if ( strKey == L"TITLE" )
		{
			pXML->AddAttribute( L"title", strValue.c_str() );
		}
		else if ( strKey == L"ALBUM" )
		{
			pXML->AddAttribute( L"album", strValue.c_str() );
		}
		else if ( strKey == L"ORIGINALALBUM" )
		{
			pXML->AddAttribute( L"origAlbum", strValue.c_str() );
		}
		else if ( strKey == L"TRACKNUMBER" )
		{
			pXML->AddAttribute( L"track", strValue.c_str() );
		}
		else if ( strKey == L"ARTIST" )
		{
			pXML->AddAttribute( L"artist", strValue.c_str() );
		}
		else if ( strKey == L"ORIGINALARTIST" )
		{
			pXML->AddAttribute( L"origArtist", strValue.c_str() );
		}
		else if ( strKey == L"DESCRIPTION" || strKey == L"COMMENT" )
		{
			pXML->AddAttribute( L"description", strValue.c_str() );
		}
		else if ( strKey == L"GENRE" )
		{
			pXML->AddAttribute( L"genre", strValue.c_str() );
		}
		else if ( strKey == L"DATE" )
		{
			pXML->AddAttribute( L"year", strValue.c_str() );
		}
		else if ( strKey == L"COPYRIGHT" )
		{
			pXML->AddAttribute( L"copyright", strValue.c_str() );
		}
		else if ( strKey == L"ENCODED-BY" || strKey == L"ENCODEDBY" || strKey == L"ENCODED BY" )
		{
			pXML->AddAttribute( L"encodedby", strValue.c_str() );
		}
		else if ( strKey == L"COMPOSER" )
		{
			pXML->AddAttribute( L"composer", strValue.c_str() );
		}
		else if ( strKey == L"ENCODERSETTINGS" || strKey == L"ENCODER" || strKey == L"ENCODING" )
		{
			pXML->AddAttribute( L"qualitynotes", strValue.c_str() );
		}
		else if ( strKey == L"USERURL" || strKey == L"USER DEFINED URL LINK" )
		{
			pXML->AddAttribute( L"link", strValue.c_str() );
		}
	}

	delete [] prOGG;

	if ( nComments )
		return false;

	uint32_t nLength = 0;

	for ( nComments = 2 ; ; nComments++ )
	{
		if ( !ReadOGGPage( hFile, nOGG, 0xFF, nComments, 0xFFFFFFFF ) )
			break;
		nLength = max( nLength, nOGG );
	}

	if ( nFrequency > 0 && nLength > 0 && ( nLength / nFrequency ) > 0 )
	{
		strComment = std::format( L"{}",  nLength / nFrequency  );
		pXML->AddAttribute( L"seconds", strComment.c_str() );

		nBitrate = GetFileSize( hFile, NULL ) / ( nLength / nFrequency ) * 8;
	}

	strComment = std::format( L"{}",  nBitrate / 1000  );
	pXML->AddAttribute( L"bitrate", strComment.c_str() );

	strComment = std::format( L"{}",  nFrequency  );
	pXML->AddAttribute( L"sampleRate", strComment.c_str() );

	strComment = std::format( L"{}",  nChannels  );
	pXML->AddAttribute( L"channels", strComment.c_str() );

	LibraryBuilder.SubmitMetadata( nIndex, CSchema::uriAudio, pXML.release() );
	return true;
}

uint8_t* CLibraryBuilderInternals::ReadOGGPage(HANDLE hFile, uint32_t& nBuffer, uint8_t nFlags, uint32_t nSequence, uint32_t nMinSize)
{
	uint32_t nMagic, nRead, nSample;
	uint8_t nByte, nChunk;

	nBuffer = 0;

	if ( ! ReadFile( hFile, &nMagic, 4, (LPDWORD)(LPDWORD)&nRead, NULL ) )
		return NULL;
	if ( nRead != 4 || nMagic != 'SggO' )
		return NULL;

	if ( ! ReadFile( hFile, &nByte, 1, (LPDWORD)(LPDWORD)&nRead, NULL ) )
		return NULL;
	if ( nRead != 1 || nByte != 0 )
		return NULL;

	if ( ! ReadFile( hFile, &nByte, 1, (LPDWORD)(LPDWORD)&nRead, NULL ) )
		return NULL;
	if ( nRead != 1 )
		return NULL;
	if ( nFlags < 0xFF && nByte != nFlags )
		return NULL;

	if ( ! ReadFile( hFile, &nSample, 4, (LPDWORD)(LPDWORD)&nRead, NULL ) )
		return NULL;
	if ( nRead != 4 )
		return NULL;

	SetFilePointer( hFile, 4 + 4, NULL, FILE_CURRENT );

	if ( ! ReadFile( hFile, &nMagic, 4, (LPDWORD)(LPDWORD)&nRead, NULL ) )
		return NULL;
	if ( nRead != 4 || nMagic != nSequence )
		return NULL;

	if ( ! ReadFile( hFile, &nMagic, 4, (LPDWORD)(LPDWORD)&nRead, NULL ) )
		return NULL;
	if ( nRead != 4 )
		return NULL;

	if ( ! ReadFile( hFile, &nByte, 1, (LPDWORD)(LPDWORD)&nRead, NULL ) )
		return NULL;
	if ( nRead != 1 )
		return NULL;

	for ( ; nByte ; nByte-- )
	{
		if ( ! ReadFile( hFile, &nChunk, 1, (LPDWORD)(LPDWORD)&nRead, NULL ) )
			break;
		if ( nRead != 1 )
			break;
		nBuffer += nChunk;
	}

	if ( nByte )
		return NULL;

	if ( nMinSize < 0xFFFFFFFF )
	{
		if ( nBuffer < nMinSize )
			return NULL;

		auto_array< uint8_t > pBuffer( new uint8_t[ nBuffer ] );
		if ( ReadFile( hFile, pBuffer.get(), nBuffer, (LPDWORD)&nRead, NULL ) &&
			nRead == nBuffer )
			return pBuffer.release();
	}
	else
	{
		SetFilePointer( hFile, nBuffer, NULL, FILE_CURRENT );
		nBuffer = nSample;
		return (uint8_t*)true;
	}

	return NULL;
}

bool CLibraryBuilderInternals::ReadOGGString(uint8_t*& pOGG, uint32_t& nOGG, std::wstring& str)
{
	if ( nOGG < 4 )
		return false;

	uint32_t nLen = *(uint32_t*)pOGG;
	pOGG += 4;
	nOGG -= 4;

	if ( nOGG < nLen )
		return false;

	wchar_t* pszOut = ( str.resize( (std::max)( size_t( nLen + 1 ), str.size() ) ), &str[0] );
	for ( ; nLen ; nLen--, nOGG-- )
		*pszOut++ = (wchar_t)*pOGG++;
	*pszOut++ = 0;
	str.resize( wcslen( str.c_str() ) );

	return true;
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilderInternals APE Monkey's Audio (threaded)

bool CLibraryBuilderInternals::ReadAPE(uint32_t nIndex, HANDLE hFile, bool bPreferFooter)
{
	uint32_t nFileSize = GetFileSize( hFile, NULL );
	if ( nFileSize < sizeof(APE_TAG_FOOTER) )
		return false;

	uint32_t nRead;
	APE_TAG_FOOTER pFooter;

	auto_ptr< CXMLElement > pXML( new CXMLElement( NULL, L"audio" ) );

	SetFilePointer( hFile, -(LONG)sizeof(pFooter), NULL, FILE_END );
	if ( ! ReadFile( hFile, &pFooter, sizeof(pFooter), (LPDWORD)&nRead, NULL ) )
		return false;

	if ( nRead != sizeof(pFooter) || strncmp( pFooter.cID, "APETAGEX", 8 ) != 0 ||
		( pFooter.nVersion != 1000 && pFooter.nVersion != 2000 ) )
	{
		if ( bPreferFooter )
			// Invalid footer, try to validate header only
			pFooter.nFields = -1;
	}

	SetFilePointer( hFile, -(LONG)pFooter.nSize, NULL, FILE_END );

	bool bHasTotalDiscsField = false, bHasDiscField = false;
	bool bHasTotalTracksField = false, bHasTrackField = false;
	std::wstring strTotalDiscsField, strTotalTracksField, strKeyWords, strArtist;
	std::wstring strDiscField, strTrackField;

	for ( int32_t nTag = 0 ; nTag < pFooter.nFields ; nTag++ )
	{
		uint32_t nLength, nFlags;

		if ( ! ReadFile( hFile, &nLength, 4, (LPDWORD)(LPDWORD)&nRead, NULL ) )
			break;
		if ( nRead != 4 || nLength > 1024 * 4 )
			break;
		if ( ! ReadFile( hFile, &nFlags, 4, (LPDWORD)(LPDWORD)&nRead, NULL ) )
			break;
		if ( nRead != 4 )
			break;

		std::wstring strKey, strValue;

		while ( strKey.length() < 255 )
		{
			uint8_t nChar;
			if ( ! ReadFile( hFile, &nChar, 1, (LPDWORD)(LPDWORD)&nRead, NULL ) )
				break;
			if ( nRead != 1 || nChar == 0 )
				break;
			strKey += (wchar_t)nChar;
		}

		if ( nRead != 1 || strKey.length() >= 255 )
			break;

		auto_array< CHAR > pszInput( new CHAR[ nLength ] );
		if ( ! ReadFile( hFile, pszInput.get(), nLength, (LPDWORD)&nRead, NULL ) )
			break;
		if ( nLength != nRead )
			break;

		strValue = UTF8Decode( pszInput.get(), nLength );

		strKey.erase( 0, strKey.find_first_not_of( L" \t\r\n" ) ); strKey.erase( strKey.find_last_not_of( L" \t\r\n" ) + 1 );
		strValue.erase( 0, strValue.find_first_not_of( L" \t\r\n" ) ); strValue.erase( strValue.find_last_not_of( L" \t\r\n" ) + 1 );

		if ( strKey.length() && strValue.length() )
		{
			ToLower( strKey );

			if ( strKey == L"title" )
			{
				pXML->AddAttribute( L"title", strValue.c_str() );
			}
			else if ( strKey == L"artist" )
			{
				pXML->AddAttribute( L"artist", strValue.c_str() );
				strArtist = strValue;
			}
			else if ( strKey == L"album" )
			{
				pXML->AddAttribute( L"album", strValue.c_str() );
			}
			else if ( strKey == L"comment" )
			{
				pXML->AddAttribute( L"description", strValue.c_str() );
			}
			else if ( strKey == L"year" )
			{
				if ( strValue.length() > 4 && strValue.find(  L"-"  ) != std::wstring::npos )
				{
					pXML->AddAttribute( L"year", strValue.substr( 0,  4  ).c_str() );
					pXML->AddAttribute( L"releaseDate", strValue.c_str() );
				}
				else
					pXML->AddAttribute( L"year", strValue.c_str() );
			}
			else if ( strKey == L"track" )
			{
				bHasTrackField = true;
				int32_t intSlashPosition = strValue.find(  L"/"  );
				if ( strValue.find(  L"/"  ) != std::wstring::npos )
				{
					bHasTotalTracksField = true;
					strTrackField = strValue.substr( 0,  intSlashPosition  );
					strTotalTracksField = strValue.substr( strValue.size() - (std::min)( size_t(  strValue.length() - intSlashPosition - 1  ), strValue.size() ) );
				}
				else
					strTrackField = strValue;
			}
			else if ( strKey == L"totaltracks" )
			{
				bHasTotalTracksField = true;
				strTotalTracksField = strValue;
			}
			else if ( strKey == L"genre" )
			{
				pXML->AddAttribute( L"genre", strValue.c_str() );
			}
			else if ( strKey.find(  L" url"  ) > 0 ) // are there any tag fields containing that?
			{
				pXML->AddAttribute( L"link", strValue.c_str() );
			}
			else if ( strKey == L"composer" )
			{
				pXML->AddAttribute( L"composer", strValue.c_str() );
			}
			else if ( strKey == L"publisher" )
			{
				pXML->AddAttribute( L"publisher", strValue.c_str() );
			}
			else if ( strKey == L"copyright" )
			{
				pXML->AddAttribute( L"copyright", strValue.c_str() );
			}
			else if ( strKey == L"producer" )
			{
				pXML->AddAttribute( L"producer", strValue.c_str() );
			}
			else if ( strKey == L"lyricist" )
			{
				pXML->AddAttribute( L"lyricist", strValue.c_str() );
			}
			else if ( strKey == L"arranger" )
			{
				pXML->AddAttribute( L"arranger", strValue.c_str() );
			}
			else if ( strKey == L"performer" )
			{
				pXML->AddAttribute( L"performer", strValue.c_str() );
			}
			else if ( strKey == L"conductor" )
			{
				pXML->AddAttribute( L"conductor", strValue.c_str() );
			}
			else if ( strKey == L"language" )
			{
				pXML->AddAttribute( L"language", strValue.c_str() );
			}
			else if ( strKey == L"disc" )
			{
				bHasDiscField = true;
				int32_t intSlashPosition = strValue.find(  L"/"  );
				if ( intSlashPosition != -1 )
				{
					bHasTotalDiscsField = true;
					strDiscField = strValue.substr( 0,  intSlashPosition  );
					strTotalDiscsField = strValue.substr( strValue.size() - (std::min)( size_t(  strValue.length() - intSlashPosition - 1  ), strValue.size() ) );
				}
				else
					strDiscField = strValue;
			}
			else if ( strKey == L"totaldiscs" )
			{
				bHasTotalDiscsField = true;
				strTotalDiscsField = strValue;
			}
			else if ( strKey == L"date" )
			{
				pXML->AddAttribute( L"releaseDate", strValue.c_str() );
			}
			else if ( strKey == L"encoded-by" || strKey == L"encodedby" || strKey == L"encoded by" )
			{
				pXML->AddAttribute( L"encodedby", strValue.c_str() );
			}
			else if ( strKey == L"involvedpeople" )
			{
				if ( strKeyWords.length() )
					strKeyWords += L"; " + strValue;
				else
					strKeyWords = strValue;
			}
			else if ( strKey == L"lyrics" || strKey == L"unsyncedlyrics" || strKey == L"unsynced lyrics" )
			{
				// pXML->AddAttribute( L"unsyncedlyrics", strValue.c_str() );
			}
			else if ( strValue != strArtist && ( strKey == L"musicbrainz album artist" || strKey == L"musicbrainz albumartist" || strKey == L"album artist" || strKey == L"albumartist" ) )
			{
				pXML->AddAttribute( L"albumArtist", strValue.c_str() );
			}
			else if ( strKey == L"musicbrainz album id" )
			{
				pXML->AddAttribute( L"mbalbumid", strValue.c_str() );
			}
			else if ( strKey == L"musicbrainz album type" )
			{
				pXML->AddAttribute( L"type", strValue.c_str() );
			}
			else if ( strKey == L"musicbrainz album artist id" )
			{
				pXML->AddAttribute( L"mbalbumartistid", strValue.c_str() );
			}
			else if ( strKey == L"musicbrainz album status" )
			{
				pXML->AddAttribute( L"albumStatus", strValue.c_str() );
			}
			else if ( strKey == L"musicbrainz aritst id" )
			{
				pXML->AddAttribute( L"mbartistid", strValue.c_str() );
			}
			else if ( strKey == L"musicbrainz non-album" && strValue == L"1" )
			{
				pXML->AddAttribute( L"type", L"Non-Album Track" );
			}
			else if ( strKey == L"musicip puid" )
			{
				pXML->AddAttribute( L"mbpuid", strValue.c_str() );
			}
			else if ( strKey == L"musicbrainz trm id" )
			{
				pXML->AddAttribute( L"mbtrmid", strValue.c_str() );
			}
			else if ( strKey == L"performersortorder" )
			{
				if ( strKeyWords.length() )
					strKeyWords += L"; " + strValue;
				else
					strKeyWords = strValue;
			}
			else if ( strKey == L"releasetime" )
			{
				pXML->AddAttribute( L"releaseDate", strValue.c_str() );
			}
			else if ( strKey == L"uniquefileid" )
			{
				pXML->AddAttribute( L"mbuniquefileid", strValue.c_str() );
			}
			else if ( strKey == L"contentgroup" )
			{
				pXML->AddAttribute( L"releasegroup", strValue.c_str() );
			}
			else if ( strKey == L"encodersettings" )
			{
				pXML->AddAttribute( L"qualitynotes", strValue.c_str() );
			}
			else if ( strKey == L"origalbum" )
			{
				pXML->AddAttribute( L"origAlbum", strValue.c_str() );
			}
			else if ( strKey == L"origartist" )
			{
				pXML->AddAttribute( L"origArtist", strValue.c_str() );
			}
			else if ( strKey == L"origfilename" )
			{
				pXML->AddAttribute( L"origFilename", strValue.c_str() );
			}
			else if ( strKey == L"origlyricist" )
			{
				pXML->AddAttribute( L"origLyricist", strValue.c_str() );
			}
			else if ( strKey == L"origyear" )
			{
				pXML->AddAttribute( L"origYear", strValue.c_str() );
			}
			else if ( strKey == L"wwwaudiosource" || strKey == L"wwwaudiofile" )
			{
				pXML->AddAttribute( L"releasegroupLink", strValue.c_str() );
			}
			else if ( strKey == L"cddbdiscid" )
			{
				pXML->AddAttribute( L"cddb", strValue.c_str() );
			}
		}
	}

	pXML->AddAttribute( L"keywords", strKeyWords.c_str() );

	if ( bHasDiscField )
	{
		if ( bHasTotalDiscsField )
			pXML->AddAttribute( L"disc", ( strDiscField + L"/" + strTotalDiscsField ).c_str() );
		else
			pXML->AddAttribute( L"disc", strDiscField.c_str() );
	}

	if ( bHasTrackField == true )
	{
		if ( bHasTotalTracksField )
			pXML->AddAttribute( L"track", ( strTrackField + L"/" + strTotalTracksField ).c_str() );
		else
			pXML->AddAttribute( L"track", strTrackField.c_str() );
	}

	if ( nFileSize < sizeof(APE_HEADER) )
		return false;

	SetFilePointer( hFile, 0, NULL, FILE_BEGIN );
	APE_HEADER pAPE = {0};
	APE_HEADER_NEW pNewAPE = {0};
	int32_t nValidSize = sizeof(pAPE);

	if ( ! ReadFile( hFile, &pAPE, nValidSize, (LPDWORD)(LPDWORD)&nRead, NULL ) )
		return false;

	// We checked if the file size is bigger than the footer, so no check is needed
	// here for the nRead bytes.

	// Signatures we handle although the headers may be invalid.
	// APE tags usually are placed in footer (it's recommended).
	bool bMAC = pAPE.cID[0] == 'M' && pAPE.cID[1] == 'A' && pAPE.cID[2] == 'C';
	bool bMPC = pAPE.cID[0] == 'M' && pAPE.cID[1] == 'P' && pAPE.cID[2] == '+';
	bool bNewAPE = false;

	if ( bMAC && pAPE.nVersion >= APE2_VERSION )
	{
		SetFilePointer( hFile, 0, NULL, FILE_BEGIN );
		nValidSize = sizeof(pNewAPE);
		if ( ! ReadFile( hFile, &pNewAPE, nValidSize, (LPDWORD)(LPDWORD)&nRead, NULL ) )
			return false;
		bNewAPE = true;
	}
	else
	{
		// just copy data to new format header and we will use it for the tests
		pNewAPE.nVersion = pAPE.nVersion;
		pNewAPE.nSampleRate = pAPE.nSampleRate;
		pNewAPE.nTotalFrames = pAPE.nTotalFrames;
		pNewAPE.nCompressionLevel = pAPE.nCompressionLevel;
		pNewAPE.nFormatFlags = pAPE.nFormatFlags;
		pNewAPE.nFinalFrameBlocks = pAPE.nFinalFrameBlocks;
		pNewAPE.nChannels = pAPE.nChannels;
		pNewAPE.nHeaderBytes = pAPE.nHeaderBytes;
		ZeroMemory( &pAPE, nValidSize ); // just in case if someone messes up the code below
	}

	bool bValidSignature = bMAC || bMPC;

	if ( (int32_t)nRead != nValidSize || !bValidSignature || pNewAPE.nSampleRate == 0 || bPreferFooter )
	{
		// APE tags in MP3 or MPC footer
		if ( pFooter.nFields > 0 && bPreferFooter )
		{
			if ( !bValidSignature )
				ScanMP3Frame( pXML.get(), hFile, 0 );
			LibraryBuilder.SubmitMetadata( nIndex, CSchema::uriAudio, pXML.release() );
			return true;
		}
		else // No APE footer and no header in MP3 or invalid APE file
			return false;
	}

	uint32_t nSamplesPerFrame;

	if ( bNewAPE )
		nSamplesPerFrame = pNewAPE.nBlocksPerFrame;
	else
	{
		nSamplesPerFrame = ( ( pNewAPE.nVersion >= 3900 ) ||
			( pNewAPE.nVersion >= 3800 && pNewAPE.nCompressionLevel == 4000 ) ) ? 73728 : 9216;
		if ( pNewAPE.nVersion >= 3950 )
			nSamplesPerFrame = 73728 * 4;
	}

	uint32_t nSamples = 0;
	if ( pNewAPE.nTotalFrames != 0 )
		nSamples = ( pNewAPE.nTotalFrames - 1 ) * nSamplesPerFrame + pNewAPE.nFinalFrameBlocks;

	if ( pNewAPE.nSampleRate == 0 )
		return false;

	uint32_t nDuration = nSamples / pNewAPE.nSampleRate;

	if ( nDuration <= 0.0 )
		return false;

	uint32_t nBitRate = ( nFileSize * 8 / nDuration + 500 ) / 1000;
	uint32_t nBitsPerSample = 0;

	if ( bNewAPE )
	{
		Hashes::Md5Hash	oApeMD5;
		std::memcpy( &oApeMD5, pNewAPE.cFileMD5, sizeof(pNewAPE.cFileMD5) );
		if ( !oApeMD5.validate() )
			return false;

		nBitsPerSample = pNewAPE.nBitsPerSample;

		// ToDo: We need MD5 hash of the file without tags...
//		if ( validAndUnequal( oApeMD5, oMD5 ) )
//			return false;
	}
	else
	{
		nBitsPerSample = ( pNewAPE.nFormatFlags & 1 ) ? 8 : ( pNewAPE.nFormatFlags & 8 ) ? 24 : 16;
	}

	if ( nBitsPerSample == 0 )
		return false;

	uint32_t nUncompressedSize = nSamples * pNewAPE.nChannels * ( nBitsPerSample / 8 );
	if ( nUncompressedSize == 0 )
		return false;

	std::wstring strItem;

	strItem = std::format( L"{}",  nBitRate  );
	pXML->AddAttribute( L"bitrate", strItem.c_str() );

	strItem = std::format( L"{}",  nDuration  );
	pXML->AddAttribute( L"seconds", strItem.c_str() );

	strItem = std::format( L"{}",  pNewAPE.nSampleRate  );
	pXML->AddAttribute( L"sampleRate", strItem.c_str() );

	strItem = std::format( L"{}",  pNewAPE.nChannels  );
	pXML->AddAttribute( L"channels", strItem.c_str() );

	LibraryBuilder.SubmitMetadata( nIndex, CSchema::uriAudio, pXML.release() );
	return true;
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilderInternals AVI (threaded)

#define FCC(ch4) ((((uint32_t)(ch4) & 0xFF) << 24) |     \
	(((uint32_t)(ch4) & 0xFF00) << 8) |    \
	(((uint32_t)(ch4) & 0xFF0000) >> 8) |  \
	(((uint32_t)(ch4) & 0xFF000000) >> 24))

bool CLibraryBuilderInternals::ReadAVI(uint32_t nIndex, HANDLE hFile)
{
	if ( GetFileSize( hFile, NULL ) < sizeof(AVI_HEADER) + 16 )
		return false;
	SetFilePointer( hFile, 0, NULL, FILE_BEGIN );

	uint32_t nID;
	uint32_t nRead, nNextOffset, nPos;
	std::string strCodec;

	ReadValueOrFail( hFile, nID, nRead, FCC('RIFF'), nIndex )
	if ( ! ReadFile( hFile, &nID, 4, (LPDWORD)(LPDWORD)&nRead, NULL ) )
		return false;
	if ( nRead != 4 )
		return false;

	if ( ! ReadFile( hFile, &nID, 4, (LPDWORD)(LPDWORD)&nRead, NULL ) )
		return false;
	if ( nRead != 4 )
		return false;
	if ( nID != FCC('AVI ') )
		// Unsupported format for example MPEGs 'CDXA'
		return true;

	// AVI files include two mandatory LIST chunks ('hdrl' and 'movi')
	// So, treat file as corrupted if they are missing

	ReadValueOrFail( hFile, nID, nRead, FCC('LIST'), nIndex )

	// Get next outer LIST offset
	if ( ! ReadFile( hFile, &nNextOffset, sizeof(uint32_t), (LPDWORD)&nRead, NULL ) )
		return false;
	if ( nRead != 4 )
		return false;

	// Remember position
	nPos = SetFilePointer( hFile, 0, NULL, FILE_CURRENT );

	ReadValueOrFail( hFile, nID, nRead, FCC('hdrl'), nIndex )
	ReadValueOrFail( hFile, nID, nRead, FCC('avih'), nIndex )

	if ( ! ReadFile( hFile, &nID, 4, (LPDWORD)(LPDWORD)&nRead, NULL ) )
		return false;
	if ( nRead != 4 )
		return false;

	AVI_HEADER pHeader;
	if ( ! ReadFile( hFile, &pHeader, sizeof(pHeader), (LPDWORD)&nRead, NULL ) )
		return false;
	if ( nRead != sizeof(pHeader) )
		return false;

	// One or more 'strl' chunks must follow the main header
	ReadValueOrFail( hFile, nID, nRead, FCC('LIST'), nIndex )
	if ( ! ReadFile( hFile, &nID, 4, (LPDWORD)(LPDWORD)&nRead, NULL ) )
		return false;
	if ( nRead != 4 )
		return false;

	ReadValueOrFail( hFile, nID, nRead, FCC('strl'), nIndex )
	ReadValueOrFail( hFile, nID, nRead, FCC('strh'), nIndex )

	if ( ! ReadFile( hFile, &nID, 4, (LPDWORD)(LPDWORD)&nRead, NULL ) )
		return false;
	if ( nRead != 4 )
		return false;

	ReadValueOrFail( hFile, nID, nRead, FCC('vids'), nIndex )
	CHAR szCodec[4];
	if ( ! ReadFile( hFile, (uint8_t*)szCodec, 4, (LPDWORD)&nRead, NULL ) )
		return false;
	if ( nRead != 4 )
		return false;
	strCodec.assign( szCodec, szCodec + 4 );

	bool bMoviFound = false, bInfoFound = false;
	auto_ptr< CXMLElement > pXML( new CXMLElement( NULL, L"video" ) );

	do
	{
		nPos += nNextOffset;
		if ( SetFilePointer( hFile, nPos, NULL, FILE_BEGIN ) == INVALID_SET_FILE_POINTER )
			break;
		ReadDwordOrBreak( hFile, nID, nRead )
		nNextOffset = 0;
		ReadDwordOrBreak( hFile, nNextOffset, nRead )
		nPos = SetFilePointer( hFile, 0, NULL, FILE_CURRENT );
		if ( nID == FCC('LIST') )
		{
			ReadDwordOrBreak( hFile, nID, nRead )
			if ( nID == FCC('movi') )
			{
				bMoviFound = true;
			}
			else if ( nID == FCC('INFO') )
			{
				bInfoFound = true;
				for ( ; ; )
				{
					ReadDwordOrBreak( hFile, nID, nRead )
					if ( (CHAR)( nID & 0x000000FF ) != 'I' )
						break;

					uint32_t nDataLength = 0;
					ReadDwordOrBreak( hFile, nDataLength, nRead )

					auto_array< CHAR > strData( new CHAR[ nDataLength ] );
					if ( ! ReadFile( hFile, (uint8_t*)strData.get(), nDataLength, (LPDWORD)&nRead, NULL ) )
						break;
					if ( nRead != nDataLength )
						break;
					switch ( nID )
					{
					case FCC('IARL'): // Archival Location
						break;
					case FCC('IART'): // Artist
						pXML->AddAttribute( L"artist", WideFromAscii( strData.get() ).c_str() );
						break;
					case FCC('IAS1'): // Language, not documented (?)
					case FCC('ILNG'):
						pXML->AddAttribute( L"language", WideFromAscii( strData.get() ).c_str() );
						break;
					case FCC('ICMS'): // Commissioned
						break;
					case FCC('ICMT'): // Comments
						pXML->AddAttribute( L"comments", WideFromAscii( strData.get() ).c_str() );
						break;
					case FCC('ICOP'): // Copyright
						pXML->AddAttribute( L"copyright", WideFromAscii( strData.get() ).c_str() );
						break;
					case FCC('IDIT'): // ???
					case FCC('ICRD'): // Creation date. List dates in year-month-day format,
									  // padding one-digit months and days with a zero on the left;
									  // for example, 1553-05-03 for May 3, 1553.
						pXML->AddAttribute( L"releaseDate", WideFromAscii( strData.get() ).c_str() );
						break;
					case FCC('ICRP'): // Cropped, for e.g. "lower-right corner"
						pXML->AddAttribute( L"qualityNotes", WideFromAscii( strData.get() ).c_str() );
						break;
					case FCC('IDIM'): // Dimensions, for example, 8.5 in h, 11 in w.
						break;
					case FCC('IDPI'): // Dots Per Inch
						break;
					case FCC('IENG'): // Engineer
						break;
					case FCC('IGNR'): // Genre
						pXML->AddAttribute( L"genre", WideFromAscii( strData.get() ).c_str() );
						break;
					case FCC('IKEY'): // Keywords
						pXML->AddAttribute( L"keywords", WideFromAscii( strData.get() ).c_str() );
						break;
					case FCC('ILGT'): // Lightness
						break;
					case FCC('IMED'): // Medium
						break;
					case FCC('INAM'): // Name
						pXML->AddAttribute( L"title", WideFromAscii( strData.get() ).c_str() );
						break;
					case FCC('IPLT'): // Palette Setting
						break;
					case FCC('IPRD'): // Product
						pXML->AddAttribute( L"type", WideFromAscii( strData.get() ).c_str() );
						break;
					case FCC('ISBJ'): // Subject
						pXML->AddAttribute( L"description", WideFromAscii( strData.get() ).c_str() );
						break;
					case FCC('ISFT'): // Software
						break;
					case FCC('ISHP'): // Sharpness
						break;
					case FCC('ISRC'): // Source
						pXML->AddAttribute( L"source", WideFromAscii( strData.get() ).c_str() );
						break;
					case FCC('ISRF'): // Source Form
						break;
					case FCC('ITCH'): // Technician
						pXML->AddAttribute( L"releasegroup", WideFromAscii( strData.get() ).c_str() );
						break;
					}

					if ( nDataLength % 2 != 0 ) // Skip padding zero byte if the data size is not even
					{
						if ( ! ReadFile( hFile, &nID, 1, (LPDWORD)(LPDWORD)&nRead, NULL ) )
							break;
						if ( nRead != 1 )
							break;
					}
				}
			}
		}
		if ( bMoviFound && bInfoFound )
			break;
	}
	while ( nNextOffset );

	if ( ! bMoviFound )
		return false;

	std::wstring strItem;

	double nTime = (double)pHeader.dwMicroSecPerFrame / 1000000.0f;
	nTime *= (double)pHeader.dwTotalFrames;
	nTime /= 60.0f;

	double nRate = 1000000.0f / (double)pHeader.dwMicroSecPerFrame;

	strItem = std::format( L"{}",  pHeader.dwWidth  );
	pXML->AddAttribute( L"width", strItem.c_str() );
	strItem = std::format( L"{}",  pHeader.dwHeight  );
	pXML->AddAttribute( L"height", strItem.c_str() );
	strItem = std::format( L"{:.3f}",  nTime  );
	pXML->AddAttribute( L"minutes", strItem.c_str() );
	strItem = std::format( L"{:.2f}",  nRate  );
	pXML->AddAttribute( L"frameRate", strItem.c_str() );
	pXML->AddAttribute( L"codec", WideFromAscii( strCodec.c_str() ).c_str() );

	LibraryBuilder.SubmitMetadata( nIndex, CSchema::uriVideo, pXML.release() );
	return true;
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilderInternals PDF (threaded)

bool CLibraryBuilderInternals::ReadPDF(uint32_t nIndex, HANDLE hFile, const wchar_t* pszPath)
{
	uint32_t nOffset, nCount, nCountStart, nPages = 0, nOffsetPrev, nFileLength = 0, nVersion;

	// TODO: Header should be within the first 1024 KB by specs

	// Check PDF version
	SetFilePointer( hFile, 0, NULL, FILE_BEGIN );
	std::wstring strLine = ReadPDFLine( hFile, false );
	if ( strLine.find(  L"%PDF"  ) == 0 )
		nCount = 7;
	else if ( strLine.find(  L"%!PS-Adobe"  ) == 0 )
		nCount = 21;
	else
		return false;
	if ( _stscanf( strLine.substr( (std::min)( size_t(  nCount  ), strLine.size() ) ).c_str(), L"%u", &nVersion ) != 1 )
		return false;
	//if ( nVersion > 5 )
	//	return false;
	strLine = ReadPDFLine( hFile, false, true, false );

	// Read PDF header
	bool bLinearized = false;
	if ( ! ReadPDFLine( hFile, false, true ).empty() )
		return false;
	strLine = ReadPDFLine( hFile, false, true );
	if ( strLine.empty() )
		strLine = ReadPDFLine( hFile, false, true );
	nCount = 0;
	while ( ! strLine.empty() && nCount < 9 && nVersion > 1 ) //read dictionary entries only from 8 lines max
	{
		int32_t nData = strLine.find(  L" "  );
		if ( nData > 0 )
		{
			std::wstring strEntry = strLine.substr( 0,  nData  );
			if ( _wcsicmp( strEntry.c_str(), L"linearized" ) == 0 )
				bLinearized = ( strLine.substr( (std::min)( size_t(  nData + 1  ), strLine.size() ) ) == L"1" );
			else if ( _wcsicmp( strEntry.c_str(), L"n" ) == 0 )
			{
				if ( _stscanf( strLine.substr( (std::min)( size_t(  nData + 1  ), strLine.size() ) ).c_str(), L"%u", &nPages ) != 1 )
					break;
			}
			else if ( _wcsicmp( strEntry.c_str(), L"l" ) == 0 )
			{
				if ( _stscanf( strLine.substr( (std::min)( size_t(  nData + 1  ), strLine.size() ) ).c_str(), L"%u", &nFileLength ) != 1 )
					break;
			}
		}
		strLine = ReadPDFLine( hFile, false, true );
		nCount++;
	}

	if ( bLinearized )
	{
		// remember position
		nOffset = SetFilePointer( hFile, 0, NULL, FILE_CURRENT );
		// if file length is not the same as in L data, the document is treated as non-linearized
		uint32_t nError;
		if ( SetFilePointer( hFile, nFileLength, NULL, FILE_BEGIN ) == INVALID_SET_FILE_POINTER &&
			( nError = GetLastError() ) != NO_ERROR )
		{
			bLinearized = false;
			nPages = 0;
		}
		else // return back
			SetFilePointer( hFile, nOffset, NULL, FILE_BEGIN );
	}

	// nOffset - the first reference position to which we will go
	// First we validate reference table and find a total number of objects
	nOffset = nOffsetPrev = 0;

	// Linearized document validation
	if ( bLinearized )
	{
		// get total object count
		if ( ReadPDFLine( hFile, false ).empty() )
			strLine = ReadPDFLine( hFile, false );
		if ( _wcsicmp( strLine.c_str(), L"endobj" ) != 0 )
			return false;

		nOffset = SetFilePointer( hFile, 0, NULL, FILE_CURRENT );
		strLine = ReadPDFLine( hFile, false );
		if ( strLine.empty() )
			strLine = ReadPDFLine( hFile, false );
		if ( _wcsicmp( strLine.c_str(), L"xref" ) != 0 )
			return false;

		strLine = ReadPDFLine( hFile, false );
		if ( _stscanf( strLine.c_str(), L"%lu %lu", &nCountStart, &nCount ) != 2 )
			return false;

		for ( uint32_t nLines = 0 ; nLines < nCount ; nLines++ )
			ReadPDFLine( hFile, false );
		nCount += nCountStart; // total number of objects
	}
	else // Non-linearized document validation
	{
		SetFilePointer( hFile, -1, NULL, FILE_END );
		strLine = ReadPDFLine( hFile, true );
		if ( strLine.empty() )
			strLine = ReadPDFLine( hFile, true );
		if ( strLine.empty() )
			strLine = ReadPDFLine( hFile, true );

		// TODO: %%EOF should be within the last 1024 KB by specs
		if ( _wcsicmp( strLine.c_str(), L"%%EOF" ) != 0 )
			return false;

		strLine = ReadPDFLine( hFile, true );
		// get last reference object number
		if ( _stscanf( strLine.c_str(), L"%lu", &nOffset ) != 1 )
			return false;

		strLine = ReadPDFLine( hFile, true );
		if ( _wcsicmp( strLine.c_str(), L"startxref" ) != 0 )
			return false;

		strLine = ReadPDFLine( hFile, true, true );
		if ( ! strLine.empty() )
			return false;

		int32_t nLines;
		for ( nLines = 10 ; nLines; --nLines )
		{
			strLine = ReadPDFLine( hFile, true );
			if ( _wcsicmp( strLine.c_str(), L"trailer" ) == 0 )
			{
				ReadPDFLine( hFile, false );
				break;
			}
		}
		if ( nLines == 0 )
			return false;
	}

	// read trailer dictionary
	strLine = ReadPDFLine( hFile, false );
	if ( strLine.empty() )
		strLine = ReadPDFLine( hFile, false );
	if ( _wcsicmp( strLine.c_str(), L"trailer" ) != 0 )
		return false;
	strLine = ReadPDFLine( hFile, false, true );
	if ( ! strLine.empty() )
		return false;
	strLine = ReadPDFLine( hFile, false, true );
	if ( strLine.empty() )
		strLine = ReadPDFLine( hFile, false, true );
	while ( ! strLine.empty() )
	{
		int32_t nData = strLine.find(  L" "  );
		if ( nData > 0 )
		{
			std::wstring strEntry = strLine.substr( 0,  nData  );
			if ( _wcsicmp( strEntry.c_str(), L"size" ) == 0 )
			{
				uint32_t nSize;
				if ( _stscanf( strLine.substr( (std::min)( size_t(  nData + 1  ), strLine.size() ) ).c_str(), L"%u", &nSize ) != 1 )
					return false;
				if ( bLinearized )
				{
					if ( nSize != nCount )
						return false;
				}
				else
					nCount = nSize;
			}
			else if ( _wcsicmp( strEntry.c_str(), L"prev" ) == 0 )
			{
				if ( _stscanf( strLine.substr( (std::min)( size_t(  nData + 1  ), strLine.size() ) ).c_str(), L"%u", &nOffsetPrev ) != 1 )
					return false;
			}
			//else if ( strEntry.CompareNoCase( _T("encrypt") ) == 0 )
			//{
			//	// if document encrypted skip it
			//	if ( strLine.Mid( nData + 1 ).CompareNoCase( _T("null") ) != 0 )
			//		return false;
			//}
		}
		strLine = ReadPDFLine( hFile, false, true );
	}
	if ( bLinearized )
	{
		// Linearized docs should have non-zero value
		if ( nOffsetPrev == 0 )
			return false;
	}

	if ( ! nCount )
		return false;
	auto_array< uint32_t > pOffset( new uint32_t[ nCount ] );
	if ( ! pOffset.get() )
		return false;
	ZeroMemory( pOffset.get(), sizeof( uint32_t ) * nCount );

	// The main part: an array is filled with the locations of objects from reference tables
	uint32_t nOffsetInfo = 0, nOffsetRoot = 0;
	while ( nOffset != 0 )
	{
		// return back and cycle through all references
		SetFilePointer( hFile, nOffset, NULL, FILE_BEGIN );
		strLine = ReadPDFLine( hFile, false );
		if ( strLine.empty() )
			strLine = ReadPDFLine( hFile, false );
		if ( _wcsicmp( strLine.c_str(), L"xref" ) != 0 )
			return false;
		strLine = ReadPDFLine( hFile, false );
		uint32_t nTemp;
		if ( _stscanf( strLine.c_str(), L"%lu %lu", &nCountStart, &nTemp ) != 2 )
			return false;
		uint32_t nTotal = nCountStart + nTemp;
		if ( nCount < nTotal )
			return false;

		// collect objects positions from the references
		for ( uint32_t nObjectNo = nCountStart ; nObjectNo < nTotal ; nObjectNo++ )
		{
			strLine = ReadPDFLine( hFile, false );
			strLine.erase( 0, strLine.find_first_not_of( L" \t\r\n" ) ), strLine.erase( strLine.find_last_not_of( L" \t\r\n" ) + 1 );
			if ( strLine.length() != 18 || strLine[  10  ] != ' ' )
				return false;
			if ( strLine[  17  ] == 'n' )
			{
				const wchar_t* pszInt = strLine.c_str();
				for ( ; *pszInt == '0' ; pszInt++ );
				if ( *pszInt != 0 )
				{
					if ( _stscanf( pszInt, L"%lu", &pOffset[ nObjectNo ] ) != 1 )
						return false;
				}
			}
		}
		strLine = ReadPDFLine( hFile, false );
		if ( strLine.empty() )
			strLine = ReadPDFLine( hFile, false );
		if ( _wcsicmp( strLine.c_str(), L"trailer" ) != 0 )
			return false;
		// Only the last data from trailers are used for /Info and /Root positions
		nOffsetPrev = 0;

		strLine = ReadPDFLine( hFile, false, true );
		if ( ! strLine.empty() )
			return false;
		strLine = ReadPDFLine( hFile, false, true );
		if ( strLine.empty() )
			strLine = ReadPDFLine( hFile, false, true );
		while ( ! strLine.empty() )
		{
			int32_t nData = strLine.find(  L" "  );
			if ( nData > 0 )
			{
				std::wstring strEntry = strLine.substr( 0,  nData  );
				if ( _wcsicmp( strEntry.c_str(), L"info" ) == 0 )
				{
					if ( _stscanf( strLine.substr( (std::min)( size_t(  nData + 1  ), strLine.size() ) ).c_str(), L"%u", &nOffsetInfo ) != 1 )
						return false;
					if ( nCount < nOffsetInfo )
						return false;
				}
				else if ( _wcsicmp( strEntry.c_str(), L"prev" ) == 0 )
				{
					if ( _stscanf( strLine.substr( (std::min)( size_t(  nData + 1  ), strLine.size() ) ).c_str(), L"%u", &nOffsetPrev ) != 1 )
						return false;
				}
				else if ( _wcsicmp( strEntry.c_str(), L"root" ) == 0 )
				{
					if ( _stscanf( strLine.substr( (std::min)( size_t(  nData + 1  ), strLine.size() ) ).c_str(), L"%u", &nOffsetRoot ) != 1 )
						return false;
				}
			}
			strLine = ReadPDFLine( hFile, false, true );
		}
		nOffset = nOffsetPrev;
	}

	// collect author, title if file name contains "book" keyword
	bool bBook = ( _tcsistr( pszPath, L"book" ) != NULL );

	auto_ptr< CXMLElement > pXML( new CXMLElement(
		NULL, bBook ? L"book" : L"wordprocessing" ) );

	if ( const wchar_t* pszName = _tcsrchr( pszPath, '\\' ) )
	{
		pszName++;

		if ( _tcsnicmp( pszName, L"ebook - ", 8 ) == 0 )
		{
			strLine = pszName + 8;
			strLine = strLine.substr( 0, strLine.find_first_of( L"." ) );
			strLine.erase( 0, strLine.find_first_not_of( L" \t\r\n" ) );
			strLine.erase( strLine.find_last_not_of( L" \t\r\n" ) + 1 );
			pXML->AddAttribute( L"title", strLine.c_str() );
		}
		else if ( _tcsnicmp( pszName, L"(ebook", 6 ) == 0 )
		{
			if ( ( pszName = _tcschr( pszName, ')' ) ) != NULL )
			{
				if ( _tcsncmp( pszName, L") - ", 4 ) == 0 )
					strLine = pszName + 4;
				else
					strLine = pszName + 1;
				strLine = strLine.substr( 0, strLine.find_first_of( L"." ) );
				strLine.erase( 0, strLine.find_first_not_of( L" \t\r\n" ) );
				strLine.erase( strLine.find_last_not_of( L" \t\r\n" ) + 1 );
				pXML->AddAttribute( L"title", strLine.c_str() );
			}
		}
	}

	// document information is not available--exit
	if ( nOffsetInfo == 0 && nOffsetRoot == 0 && !bBook )
		return false;

/*	// Get XMP metadata; Not implemented, we should prefer XMP if the file creation time was less
	// than metadata timestamp
	// Get matadata from catalog dictionary if available
	DWORD nOffsetMeta = 0;
	if ( nOffsetRoot != 0 )
	{
		CString strSeek;
		strSeek = std::format( L"{} 0 obj", nOffsetRoot );
		SetFilePointer( hFile, pOffset[ nOffsetRoot ], NULL, FILE_BEGIN );
		strLine = ReadLine( hFile, (LPCTSTR)_T("<") );
		if ( strLine == strSeek )
		{
			if ( ReadLine( hFile, (LPCTSTR)_T("<") ).IsEmpty() &&
				 ReadLine( hFile, (LPCTSTR)_T("/") ).IsEmpty() &&
				 ReadLine( hFile, (LPCTSTR)_T("/") ).MakeLower() == _T("type") &&
				 ReadLine( hFile, (LPCTSTR)_T("/") ).MakeLower() == _T("catalog") )
			{
				strLine = ReadLine( hFile, true );
				while ( !strLine.IsEmpty() )
				{
					CString strEntry;
					int nData = 0;
					nData = strLine.Find( _T(" ") );
					strEntry = ToLower( strLine.Left( nData ) );
					if ( strEntry == _T("metadata") )
					{
						if ( _stscanf( strLine.substr( nData + 1 ).c_str(), L"%lu", &nOffsetMeta ) != 1 )
							return false;
					}
					strLine = ReadLine( hFile, true );
				}
			}
		}
	}

	if ( nOffsetMeta != 0 )
	{
		SetFilePointer( hFile, pOffset[ nOffsetMeta ], NULL, FILE_BEGIN );
		strLine = ReadLine( hFile ); //xxx 0 obj
		strLine = ReadLine( hFile ); //<</Type /Matadata /Subtype /XML /Length xxx
		strLine = ReadLine( hFile ); //stream
		strLine = ReadLine( hFile ); //XML metadata
		strLine = ReadLine( hFile ); //endstream
		strLine = ReadLine( hFile ); //endobj
	}*/

	// No page number in info, count manually
	if ( nPages == 0 )
	{
		int32_t nObjPos = 0;
		for ( nOffset = 0 ; nOffset < nCount ; nOffset++ )
		{
			if ( pOffset[ nOffset ] == 0 )
				continue;
			SetFilePointer( hFile, pOffset[ nOffset ], NULL, FILE_BEGIN );

			strLine = ReadPDFLine( hFile, false, true );
			nObjPos = strLine.find(  L"obj"  );
			if ( nObjPos < 0 )
				break;

			// object after object, so we read more than one
			if ( strLine.find(  L"obj", nObjPos + 1  ) != std::wstring::npos )
				continue;

			strLine = ReadPDFLine( hFile, false, true );
			if ( strLine.empty() )
			{
				strLine = ReadPDFLine( hFile, false, true );
				if ( strLine.empty() )
					strLine = ReadPDFLine( hFile, false, true );
				while ( ! strLine.empty() )
				{
					if ( _wcsicmp( strLine.c_str(), L"type" ) == 0 )
					{
						strLine = ReadPDFLine( hFile, false, true );
						if ( _wcsicmp( strLine.c_str(), L"page" ) == 0 )
							nPages++;
						break;
					}
					strLine = ReadPDFLine( hFile, false, true );
				}
			}
		}
	}

	// get metadata from info object if available
	if ( nOffsetInfo )
	{
		std::wstring strSeek;
		strSeek = std::format( L"{} 0 obj",  nOffsetInfo  );
		SetFilePointer( hFile, pOffset[ nOffsetInfo ], NULL, FILE_BEGIN );
		strLine = ReadPDFLine( hFile, false, true, false );
		if ( _wcsicmp( strLine.c_str(), strSeek.c_str() ) == 0 )
		{
			strLine = ReadPDFLine( hFile, false, true );
			if ( ! strLine.empty() )
				return false;
			strLine = ReadPDFLine( hFile, false, true );
			if ( strLine.empty() )
				strLine = ReadPDFLine( hFile, false, true );
			while ( ! strLine.empty() )
			{
				std::wstring strEntry;
				int32_t nData = strLine.find(  L"("  );
				if ( nData > 0 )
				{
					strEntry = strLine.substr( 0,  nData  );
					strEntry.erase( 0, strEntry.find_first_not_of( L" \t\r\n" ) );
					strEntry.erase( strEntry.find_last_not_of( L" \t\r\n" ) + 1 );
					strLine = strLine.substr( (std::min)( size_t(  nData  ), strLine.size() ) );
				}
				else
				{
					nData = strLine.find(  L"<"  );
					if ( nData > 0 )
					{
						strEntry = strLine.substr( 0,  nData  );
					strEntry.erase( 0, strEntry.find_first_not_of( L" \t\r\n" ) );
					strEntry.erase( strEntry.find_last_not_of( L" \t\r\n" ) + 1 );
						strLine = strLine.substr( (std::min)( size_t(  nData  ), strLine.size() ) );
					}
					else
					{
						strEntry = strLine;
						strLine.clear();
					}
				}

				// read further if string reading was stopped at "/>" characters
				// inside parentheses and restore missing character
				if ( strLine[  0  ] == L'(' && strLine.back() != L')' )
				{
					if (strLine.find( L")" ) != std::wstring::npos) {
						strLine = strLine.substr( 0, strLine.find( L")" ) +1  );
					}
					else {
						uint32_t nRead = 1;
						while (nRead)
						{
							// Restore character
							CHAR cChar;
							SetFilePointer(hFile, -1, NULL, FILE_CURRENT);
							if (!ReadFile(hFile, &cChar, 1, (LPDWORD)&nRead, NULL))
								break;
							strLine += cChar;

							std::wstring strNextLine = ReadPDFLine(hFile, false, true);

							// Workaround for string with embedded zero bytes
							for (int32_t i = 0; i < strNextLine.length(); i++)
								strLine += strNextLine[ i ];

							if (strLine[ strLine.length() - 1 ] == L')')
								break;
						}
					}
					
				}

				const std::wstring strDecodedLine = DecodePDFText( strLine );

				if ( _wcsicmp( strEntry.c_str(), L"title" ) == 0 )
					pXML->AddAttribute( L"title", strDecodedLine.c_str() );
				else if ( _wcsicmp( strEntry.c_str(), L"author" ) == 0 )
					pXML->AddAttribute( L"author", strDecodedLine.c_str() );
				else if ( _wcsicmp( strEntry.c_str(), L"subject" ) == 0 )
					pXML->AddAttribute( L"subject", strDecodedLine.c_str() );
				else if ( _wcsicmp( strEntry.c_str(), L"keywords" ) == 0 )
					pXML->AddAttribute( L"keywords", strDecodedLine.c_str() );
				else if ( _wcsicmp( strEntry.c_str(), L"company" ) == 0 )
					pXML->AddAttribute( bBook ? L"publisher" : L"copyright", strDecodedLine.c_str() );
				//else if ( strEntry.CompareNoCase( _T("creator") ) == 0 )
				//else if ( strEntry.CompareNoCase( _T("producer") ) == 0 )
				//else if ( strEntry.CompareNoCase( _T("moddate") ) == 0 )
				//else if ( strEntry.CompareNoCase( _T("creationdate") ) == 0 )
				//else if ( strEntry.CompareNoCase( _T("sourcemodified") ) == 0 )

				strLine = ReadPDFLine( hFile, false, true );
			}
		}
	}

	if ( nPages > 0 )
	{
		strLine = std::format( L"{}",  nPages  );
		pXML->AddAttribute( L"pages", strLine.c_str() );
	}

	if ( bBook )
	{
		pXML->AddAttribute( L"format", L"PDF" );
		pXML->AddAttribute( L"back", L"Digital" );
		LibraryBuilder.SubmitMetadata( nIndex, CSchema::uriBook, pXML.release() );
	}
	else
	{
		pXML->AddAttribute( L"format", L"Adobe Acrobat PDF" );
		std::wstring strTemp;
		strTemp = std::format( L"1.{}",  nVersion  );
		pXML->AddAttribute( L"formatVersion", strTemp.c_str() );
		LibraryBuilder.SubmitMetadata( nIndex, CSchema::uriDocument, pXML.release() );
	}
	return true;
}

inline char unhex(wchar_t c)
{
	if ( c >= L'0' && c <= L'9' )
		return (char)( c - L'0' );
	else if ( c >= L'A' && c <= L'F' )
		return (char)( c - L'A' + 10 );
	else if ( c >= L'a' && c <= L'f' )
		return (char)( c - L'a' + 10 );
	else
		return 0;
}

std::wstring	CLibraryBuilderInternals::DecodePDFText(std::wstring strInput)
{
	if ( strInput.length() < 2 )
		return strInput;

	bool bHex = false;
	CHAR nFactor = 1;

	if ( strInput[  0  ] == '(' && strInput.substr( strInput.size() - (std::min)( size_t(  1  ), strInput.size() ) ) == L")" )
	{
		strInput = strInput.substr( (std::min)( size_t(  1 ), strInput.size() ),  strInput.length() - 2  );
		// Acrobat Reader doesn't decode (<XX>) strings created
		// by Acrobat Distiller 6 but we do
		if ( strInput[  0  ] == '<' && strInput.substr( strInput.size() - (std::min)( size_t(  1  ), strInput.size() ) ) == L">" )
		{
			bHex = true; // hexadecimal encoding
			nFactor = 2;
			/* Replace */ for ( size_t rpos = 0; ( rpos = strInput.find(  L"\\ ", rpos ) ) != std::wstring::npos; ) { strInput.replace( rpos, wcslen(  L"\\ " ),  L""  ); rpos += wcslen(  L""  ); };
			strInput = strInput.substr( (std::min)( size_t(  1 ), strInput.size() ),  strInput.length() - 2  );
			if ( strInput.length() % 2 != 0 )
				strInput += L"0";
		}
	}
	else if ( strInput[  0  ] == '<' )
	{
		bHex = true; // hexadecimal encoding
		nFactor = 2;
		/* Replace */ for ( size_t rpos = 0; ( rpos = strInput.find(  L"\\ ", rpos ) ) != std::wstring::npos; ) { strInput.replace( rpos, wcslen(  L"\\ " ),  L""  ); rpos += wcslen(  L""  ); };
		strInput = strInput.substr( (std::min)( size_t(  1 ), strInput.size() ),  strInput.length() - 2  );

		// the last zero can be omitted
		if ( strInput.length() % 2 != 0 )
			strInput += L"0";
	}
	else
		return strInput;

	if ( strInput.empty() )
		return std::wstring();

	std::wstring strResult;
	bool bWide = false;
	uint32_t nByte = strInput.length() / nFactor; // string length in bytes

	if ( bHex && strInput.substr( 0,  4  ) == L"FEFF" )
	{
		bWide = true;
	}

	auto_array< wchar_t > pByte( new wchar_t[ nByte + 1 ] );

	if ( bHex )
	{
		const wchar_t* p = strInput.c_str();
		if ( bWide )
		{
			for ( uint32_t nHex = 0 ; nHex < nByte / 2; nHex++, p += 4 )
			{
				pByte[ nHex ] =
					(wchar_t)unhex( p[ 0 ] ) << 12 |
					(wchar_t)unhex( p[ 1 ] ) <<  8 |
					(wchar_t)unhex( p[ 2 ] ) <<  4 |
					(wchar_t)unhex( p[ 3 ] );
			}
			pByte[ nByte / 2 ] = 0;
		}
		else
		{
			for ( uint32_t nHex = 0 ; nHex < nByte; nHex++, p += 2 )
			{
				pByte[ nHex ] =
					(wchar_t)unhex( p[ 0 ] ) <<  4 |
					(wchar_t)unhex( p[ 1 ] );
			}
			pByte[ nByte ] = 0;
		}
	}
	else
	{
		uint32_t nShift = 0;
		for ( uint32_t nChar = 0 ; nChar < nByte && nChar >= nShift; nChar++ )
		{
			wchar_t nTemp = strInput[  nChar  ];
			if ( nTemp == '\\' && nChar + 1 < nByte )
			{
				nTemp = strInput[  nChar + 1  ];
				if ( nTemp == 't' )
					pByte[ nChar - nShift ] = '\t';
				else if ( nTemp == 'r' )
					pByte[ nChar - nShift ] = '\r';
				else if ( nTemp == 'n' )
					pByte[ nChar - nShift ] = '\n';
				else if ( nTemp == 'f' )
					pByte[ nChar - nShift ] = '\f';
				else if ( nTemp == 'b' )
					pByte[ nChar - nShift ] = '\b';
				else if ( nTemp == '\\' )
					pByte[ nChar - nShift ] = '\\';
				else if ( nTemp == '(' )
					pByte[ nChar - nShift ] = '(';
				else if ( nTemp == ')' )
					pByte[ nChar - nShift ] = ')';
				else
				{
					// Octal encoding tests
					int32_t nWChar = 0;
					if ( nChar + 3 < nByte &&
						_stscanf( strInput.substr( (std::min)( size_t(  nChar + 1 ), strInput.size() ),  3  ).c_str(), L"%", &nWChar ) == 1 )
					{
						pByte[ nChar - nShift ] = wchar_t(nWChar);
						nShift += 2;
						nChar += 2;
					}
					else if ( nChar + 2 < nByte &&
						_stscanf( strInput.substr( (std::min)( size_t(  nChar + 1 ), strInput.size() ),  2  ).c_str(), L"%", &nWChar ) == 1 )
					{
						pByte[ nChar - nShift ] = wchar_t(nWChar);
						nShift++;
						nChar++;
					}
					else if ( _stscanf( strInput.substr( (std::min)( size_t(  nChar + 1 ), strInput.size() ),  1  ).c_str(), L"%", &nWChar ) == 1 )
					{
						pByte[ nChar - nShift ] = wchar_t(nWChar);
					}
					// backslash with a space is ignored--the backslash at the end just breaks a line
					// (we replaced separators while reading a file)
					else if ( strInput.substr( (std::min)( size_t(  nChar + 1 ), strInput.size() ),  1  ) != L" " )
					{
						// if everything else only backslash is ignored
						nShift++;
						continue;
					}
					else
						nShift++;
				}
				nShift++;
				nChar++;
			}
			else
				pByte[ nChar - nShift ] = nTemp;
		}
		nByte -= nShift;
	}

	int16_t bCharsToMove = 0;
	if ( nByte > 2 )
	{
		if ( pByte[ 0 ] == 0xFEFF )	// UTF-16, big endian
			bCharsToMove = 1;
		else if ( pByte[ 0 ] == 0x00FE && pByte[ 1 ] == 0x00FF )
			bCharsToMove = 2;
	}

	if ( bWide || bCharsToMove == 0 )
	{
		CopyMemory( ( strResult.resize( (std::max)( size_t( nByte ), strResult.size() ) ), &strResult[0] ),
			pByte.get() + bCharsToMove, ( nByte - bCharsToMove ) * sizeof( wchar_t ) );
		strResult.resize( nByte - bCharsToMove );
	}
	else
	{
		nByte = ( nByte - bCharsToMove ) / 2;
		wchar_t* pszDest = ( strResult.resize( (std::max)( size_t( nByte ), strResult.size() ) ), &strResult[0] );
		for ( uint32_t nPos = 0 ; nPos < nByte ; nPos++ )
		{
			pszDest[ nPos ] =
				pByte[ nPos * 2 + 1 + bCharsToMove ] |
				pByte[ nPos * 2     + bCharsToMove ] << 8;
		}
		strResult.resize( nByte );
	}


	// strip off language and country codes
	// could be useful in the future...
	int32_t nEscapeStart = 0;
	do
	{
		nEscapeStart = strResult.find(  L"\x001B"  );
		if ( nEscapeStart != -1 )
		{
			int32_t nEscapeEnd = strResult.find(  L"\x001B", nEscapeStart + 1  );
			if ( nEscapeEnd != -1 )
				strResult = strResult.substr( 0,  nEscapeStart - 1  ) + strResult.substr( (std::min)( size_t(  nEscapeEnd + 1  ), strResult.size() ) );
			else
				strResult = strResult.substr( (std::min)( size_t(  nEscapeStart + 1  ), strResult.size() ) );
		}
	}
	while ( nEscapeStart != -1 );

	return strResult.erase( 0, strResult.find_first_not_of( L" \t\r\n" ) ), strResult.erase( strResult.find_last_not_of( L" \t\r\n" ) + 1 );
}

std::wstring CLibraryBuilderInternals::ReadPDFLine(HANDLE hFile, bool bReverse, bool bComplex, bool bSplitter)
{
	bool bGt = false, bLt = false;
	uint32_t nRead, nLength;
	wchar_t cChar = 0;
	std::wstring str;

	for ( nLength = 0 ; ReadFile( hFile, &cChar, 1, (LPDWORD)(LPDWORD)&nRead, NULL ) && nRead == 1 && nLength++ < 4096 ; )
	{
		if ( bReverse )
			if ( SetFilePointer( hFile, -2, NULL, FILE_CURRENT ) == 0 )
				break;
		if ( ! bComplex )
		{
			// lines can end with \r, \n or \r\n
			if ( bReverse )
			{
				if ( cChar == '\r' )
					break;
				if ( cChar == '\n' )
				{
					if ( ! ReadFile( hFile, &cChar, 1, (LPDWORD)(LPDWORD)&nRead, NULL ) )
						break;
					if ( cChar == '\r' )
						SetFilePointer( hFile, -2, NULL, FILE_CURRENT );
					else
						SetFilePointer( hFile, -1, NULL, FILE_CURRENT );
					break;
				}
			}
			else
			{
				if ( cChar == '\n' )
					break;
				if ( cChar == '\r' )
				{
					if ( ! ReadFile( hFile, &cChar, 1, (LPDWORD)(LPDWORD)&nRead, NULL ) )
						break;
					if ( cChar != '\n' )
						SetFilePointer( hFile, -1, NULL, FILE_CURRENT );
					break;
				}
			}
		}
		else
		{
			// Format: <</parameter1/parameter2...>>\r\n
			if ( bSplitter && cChar == '/' )	// "/" - parameter splitter
			{
				if ( str.empty() )
					continue;					// skip first "/"
				else
					break;						// got ending "/"
			}
			else if ( cChar == '>' )			// ">>" - end of parameters
			{
				if ( bGt )
				{
					if ( bReverse )
					{
						str = str.substr( str.size() - (std::min)( size_t(  str.length() - 1  ), str.size() ) );
						if ( ! str.empty() )
							SetFilePointer( hFile, 2, NULL, FILE_CURRENT );
					}
					else
					{
						str = str.substr( 0,  str.length() - 1  );
						if ( ! str.empty() )
							SetFilePointer( hFile, -2, NULL, FILE_CURRENT );
					}
					break;
				}
				bGt = true;
			}
			else if ( cChar == '<' )			// "<<" - start of parameters
			{
				if ( bLt )
				{
					if ( bReverse )
					{
						str = str.substr( str.size() - (std::min)( size_t(  str.length() - 1  ), str.size() ) );
						if ( ! str.empty() )
							SetFilePointer( hFile, 2, NULL, FILE_CURRENT );
					}
					else
					{
						str = str.substr( 0,  str.length() - 1  );
						if ( ! str.empty() )
							SetFilePointer( hFile, -2, NULL, FILE_CURRENT );
					}
					break;
				}
				bLt = true;
			}
			else
			{
				bGt = false;
				bLt = false;
				if ( cChar == '\n' || cChar == '\r' )
					cChar = ' ';
			}
		}
		if ( bReverse )
			str = cChar + str;
		else
			str += cChar;
	}

	str.erase( 0, str.find_first_not_of( L" \t\r\n" ) );

	// workaround to trim from right if zero bytes are present
	// between the beginning and the end
	nLength = str.length();
	while ( nLength && str[  nLength - 1  ] == ' ' )
	{
		str = str.substr( 0,  nLength - 1  );
		nLength--;
	}
	return str;
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilderInternals CHM (threaded)

bool CLibraryBuilderInternals::ReadCHM(uint32_t nIndex, HANDLE hFile, const wchar_t* pszPath)
{
	CHAR szMagic[4];
	uint32_t nVersion, nIHDRSize, nLCID, nRead, nPos, nComprVersion;
	QWORD nContentOffset;
	const uint32_t MAX_LENGTH_ALLOWED = 8192;

	SetFilePointer( hFile, 0, NULL, FILE_BEGIN );
	if ( ! ReadFile( hFile, szMagic, 4, (LPDWORD)(LPDWORD)&nRead, NULL ) )
		return false;

	if ( nRead != 4 || strncmp( szMagic, "ITSF", 4 ) != 0 )
		return LibraryBuilder.SubmitCorrupted( nIndex );
	if ( GetFileSize( hFile, NULL ) < 510 )
		return LibraryBuilder.SubmitCorrupted( nIndex );

	// Get CHM file version number
	if ( ! ReadFile( hFile, &nVersion, sizeof(nVersion), (LPDWORD)&nRead, NULL ) )
		return false;
	if ( nRead != sizeof(nVersion) || nVersion < 3 )
		return false; // In Version 2 files, content section data offset is not there

	// Get initial header size
	if ( ! ReadFile( hFile, &nIHDRSize, sizeof(nIHDRSize), (LPDWORD)&nRead, NULL ) )
		return false;
	if ( nRead != sizeof(nIHDRSize) || nIHDRSize == 0 )
		return LibraryBuilder.SubmitCorrupted( nIndex );
	nPos = nIHDRSize - sizeof(nContentOffset);

	// Get Windows LCID of machine on which the file was compiled;
	// Always located at offset 20
	SetFilePointer( hFile, 20, NULL, FILE_BEGIN );
	if ( ! ReadFile( hFile, &nLCID, sizeof(nLCID), (LPDWORD)&nRead, NULL ) )
		return false;
	if ( nRead != sizeof(nLCID) )
		return LibraryBuilder.SubmitCorrupted( nIndex );
	if ( !IsValidLocale( nLCID, LCID_SUPPORTED ) )
		nLCID = 1033;

	// Read the last qword from the end of header; it contains content section data offset
	SetFilePointer( hFile, nPos, NULL, FILE_BEGIN );
	if ( ! ReadFile( hFile, &nContentOffset, sizeof(nContentOffset), (LPDWORD)&nRead, NULL ) )
		return false;
	if ( nRead != sizeof(nContentOffset) )
		return LibraryBuilder.SubmitCorrupted( nIndex );
	if ( nContentOffset == 0 )
		return false;

	// Go to compressed control data and check version;
	// Content section data always takes 110 bytes (?)
	nContentOffset += 110;
	uint32_t nError = NO_ERROR;
	uint32_t nSizeLow	= (uint32_t)( nContentOffset & 0xFFFFFFFF );
	uint32_t nSizeHigh	= (uint32_t)( nContentOffset >> 32 );

	nSizeLow = SetFilePointer( hFile, nSizeLow, (LONG*)&nSizeHigh, FILE_BEGIN );
	if ( nSizeLow == INVALID_SET_FILE_POINTER &&
		( nError = GetLastError() ) != NO_ERROR )
	{
		return LibraryBuilder.SubmitCorrupted( nIndex );
	}
	if ( ! ReadFile( hFile, szMagic, 4, (LPDWORD)(LPDWORD)&nRead, NULL ) )
		return false;
	if ( nRead != 4 || strncmp( szMagic, "LZXC", 4 ) != 0 ) // compression method
		return false;
	if ( ! ReadFile( hFile, &nComprVersion, sizeof(nComprVersion), (LPDWORD)&nRead, NULL ) )
		return false;
	if ( nRead != sizeof(nComprVersion) || nComprVersion != 2 ) // Note: MS Reader books has version 3
		return false;

	// Read no more than 8192 bytes to find "HHA Version" string
	CHAR szByte[1];
	CHAR szFragment[16] = {}; // // "HA Version" string
	bool bCorrupted = false;
	bool bHFound = false;
	int32_t nFragmentPos = 0;

	for ( nPos = 0; ReadFile( hFile, &szByte, 1, (LPDWORD)(LPDWORD)&nRead, NULL ) && nPos++ < MAX_LENGTH_ALLOWED ; )
	{
		if ( nRead != 1 )
		{
			bCorrupted = true;
			break;
		}
		if ( szByte[0] == 'H' )
		{
			nFragmentPos = 0;
			szFragment[0] = 'H';
			bHFound = true;
		}
		else
		{
			nFragmentPos++;
			if ( bHFound )
			{
				if ( IsCharacter( szByte[0] ) )
					szFragment[ nFragmentPos ] = szByte[0];
				else
					szFragment[ nFragmentPos ] = ' ';
			}
		}
		if ( nFragmentPos == 9 )
		{
			if ( strncmp( szFragment, "HA Version", 10 ) == 0 )
			{
				// Remember position two words before;
				// the second word is data entry length
				nPos = SetFilePointer( hFile, 0, NULL, FILE_CURRENT ) - 15;
				break;
			}
			else
			{
				nFragmentPos = 0;
				bHFound = false;
			}
		}
	}
	if ( bCorrupted )
	{
		return LibraryBuilder.SubmitCorrupted( nIndex );
	}
	if ( strncmp( szFragment, "HA Version", 10 ) != 0 && nPos == MAX_LENGTH_ALLOWED + 1 )
	{
		return false;
	}

	// Collect author, title if file name contains "book" keyword
	std::wstring strLine;
	bool bBook = ( _tcsistr( pszPath, L"book" ) != NULL );

	auto_ptr< CXMLElement > pXML( new CXMLElement(
		NULL, bBook ? L"book" : L"wordprocessing" ) );

	if ( const wchar_t* pszName = _tcsrchr( pszPath, '\\' ) )
	{
		pszName++;

		if ( _tcsnicmp( pszName, L"ebook - ", 8 ) == 0 )
		{
			strLine = pszName + 8;
			strLine = strLine.substr( 0, strLine.find_first_of( L"." ) );
			strLine.erase( 0, strLine.find_first_not_of( L" \t\r\n" ) );
			strLine.erase( strLine.find_last_not_of( L" \t\r\n" ) + 1 );
			pXML->AddAttribute( L"title", strLine.c_str() );
		}
		else if ( _tcsnicmp( pszName, L"(ebook", 6 ) == 0 )
		{
			if ( ( pszName = _tcschr( pszName, ')' ) ) != NULL )
			{
				if ( _tcsncmp( pszName, L") - ", 4 ) == 0 )
					strLine = pszName + 4;
				else
					strLine = pszName + 1;
				strLine = strLine.substr( 0, strLine.find_first_of( L"." ) );
				strLine.erase( 0, strLine.find_first_not_of( L" \t\r\n" ) );
				strLine.erase( strLine.find_last_not_of( L" \t\r\n" ) + 1 );
				pXML->AddAttribute( L"title", strLine.c_str() );
			}
		}
	}

	// Meta data extraction
	uint16_t nData;
	CHARSETINFO csInfo;
	std::wstring strTemp;
	wchar_t *pszBuffer = NULL;
	UINT nCodePage = CP_ACP;
	uint32_t nCwc;
	uint32_t charSet = DEFAULT_CHARSET;
	bool bHasTitle = false;

	// Find default ANSI codepage for given LCID
	uint32_t nLength = GetLocaleInfo( nLCID, LOCALE_IDEFAULTANSICODEPAGE, NULL, 0 );
	pszBuffer = (wchar_t*)LocalAlloc( LPTR, ( nLength + 1 ) * sizeof(wchar_t) );
	nCwc = GetLocaleInfo( nLCID, LOCALE_IDEFAULTANSICODEPAGE, pszBuffer, nLength );
	if ( nCwc > 0 )
	{
		strTemp = pszBuffer;
		strTemp = strTemp.substr( 0,  nCwc - 1  );
		_stscanf( strTemp.c_str(), L"%lu", &charSet );
		if ( TranslateCharsetInfo( (LPDWORD)(DWORD_PTR)charSet, &csInfo, TCI_SRCCODEPAGE ) )
			nCodePage = csInfo.ciACP;
	}
	SetFilePointer( hFile, nPos, NULL, FILE_BEGIN );

	for ( int32_t nCount = 1 ; nCount < 5 && !bCorrupted ; nCount++ ) // nCount may be up to 6
	{
		// Unknown data
		if ( ! ReadFile( hFile, &nData, sizeof(nData), (LPDWORD)&nRead, NULL ) )
			break;
		if ( nRead != sizeof(nData) )
			bCorrupted = true;

		// Entry length
		if ( ! ReadFile( hFile, &nData, sizeof(nData), (LPDWORD)&nRead, NULL ) )
			break;
		if ( nRead != sizeof(nData) )
			bCorrupted = true;
		if ( nData == 0 )
			break;
		if ( bCorrupted )
			nData = 1;

		auto_array< CHAR > szMetadata( new CHAR[ nData ] );
		if ( ! ReadFile( hFile, szMetadata.get(), nData, (LPDWORD)&nRead, NULL ) )
			break;
		if ( nRead != nData )
			bCorrupted = true;

		if ( nCount == 2 )
			continue;

		// Convert meta data string from ANSI to unicode
		int32_t nWide = MultiByteToWideChar( nCodePage, 0, szMetadata.get(), nData, NULL, 0 );
		wchar_t* pszOutput = ( strLine.resize( (std::max)( size_t( nWide + 1 ), strLine.size() ) ), &strLine[0] );
		MultiByteToWideChar( nCodePage, 0, szMetadata.get(), nData, pszOutput, nWide );
		pszOutput[ nWide ] = 0;
		strLine.resize( wcslen( strLine.c_str() ) );
		strLine.erase( 0, strLine.find_first_not_of( L" \t\r\n" ) ), strLine.erase( strLine.find_last_not_of( L" \t\r\n" ) + 1 );

		int32_t n;

		switch ( nCount )
		{
		case 1: // version number
			n = strLine.rfind(  ' '  );
			strLine = strLine.substr( (std::min)( size_t(  n + 1  ), strLine.size() ) );
			if ( !bBook )
				pXML->AddAttribute( L"formatVersion", strLine.c_str() );
			break;
		case 2: // unknown data
			break;
		case 3: // redirection url
			ToLower( strLine );
			if ( strLine.substr( 0,  7  ) == L"ms-its:" )
			{
				n = strLine.find(  L"::", 7  );
				strTemp = _tcsrchr( pszPath, '\\' );
				strTemp = strTemp.substr( (std::min)( size_t(  1  ), strTemp.size() ) );
				ToLower( strTemp );
				std::wstring strTrimmed = strLine.substr( (std::min)( size_t(  7 ), strLine.size() ),  n - 7  );
				strTrimmed.erase( 0, strTrimmed.find_first_not_of( L" \t\r\n" ) );
				strTrimmed.erase( strTrimmed.find_last_not_of( L" \t\r\n" ) + 1 );
				if ( strTrimmed != strTemp )
					bCorrupted = true; // it requires additional file
			}
			else if ( strLine.substr( 0,  7  ) == L"http://" )
				bCorrupted = true; // redirects to external resource; may be dangerous
			break;
		case 4: // title
			if ( strLine.empty() )
				break;
			n = strLine.find(  ','  );
			strTemp = strLine.substr( 0,  n  );
			ToLower( strTemp );
			if ( _wcsicmp( strLine.c_str(), L"htmlhelp" ) != 0 &&
				 strTemp != L"arial" && strTemp != L"tahoma" &&
				 strTemp != L"times new roman" && strTemp != L"verdana" &&
				 _wcsicmp( strLine.c_str(), L"windows" ) != 0 )
			{
				bHasTitle = true;
				n = strLine.rfind(  '\\'  ); // remove paths in title
				strLine = strLine.substr( (std::min)( size_t(  n + 1  ), strLine.size() ) );
				pXML->AddAttribute( L"title", strLine.c_str() );
			}
			break;
		}
		if ( bCorrupted )
			return LibraryBuilder.SubmitCorrupted( nIndex );
	}

	if ( !bHasTitle )
		return false;

	pXML->AddAttribute( L"format", L"Compiled HTML Help" );
	if ( bBook )
	{
		pXML->AddAttribute( L"back", L"Digital" );
		strTemp = CSchema::uriBook;
	}
	else
		strTemp = CSchema::uriDocument;

	LibraryBuilder.SubmitMetadata( nIndex, strTemp.c_str(), pXML.release() );
	return true;
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilderInternals TORRENT

bool CLibraryBuilderInternals::ReadTorrent(uint32_t nIndex, HANDLE /*hFile*/, const wchar_t* pszPath)
{
	CBTInfo oTorrent;
	if ( ! oTorrent.LoadTorrentFile( pszPath ) )
		return false;

	auto_ptr< CXMLElement > pXML( new CXMLElement( NULL, L"torrent" ) );

	if ( oTorrent.m_oBTH )
		pXML->AddAttribute( L"hash", oTorrent.m_oBTH.toString().c_str() );
	if ( oTorrent.HasTracker() )
		pXML->AddAttribute( L"tracker", oTorrent.GetTrackerAddress().c_str() );
	if ( oTorrent.m_nEncoding )
	{
		std::wstring sEncoding;
		sEncoding = std::format( L"CP{}",  oTorrent.m_nEncoding  );
		pXML->AddAttribute( L"encoding", sEncoding.c_str() );
	}
	if ( oTorrent.m_tCreationDate )
	{
		CTime oTime( (time_t)oTorrent.m_tCreationDate );
		pXML->AddAttribute( L"creationdate", oTime.Format( L"%Y-%m-%d  %H:%M" ) );
	}
	if ( oTorrent.m_sCreatedBy.length() )
		pXML->AddAttribute( L"createdby", oTorrent.m_sCreatedBy.c_str() );
	if ( oTorrent.m_sComment.length() )
		pXML->AddAttribute( L"comments", oTorrent.m_sComment.c_str() );
	pXML->AddAttribute( L"privateflag", oTorrent.m_bPrivate ? L"true" : L"false" );

	LibraryBuilder.SubmitMetadata( nIndex, CSchema::uriBitTorrent, pXML.release() );
	return true;
}

//////////////////////////////////////////////////////////////////////
// CLibraryBuilderInternals DJVU

bool CLibraryBuilderInternals::ReadDJVU(uint32_t nIndex, HANDLE hFile)
{
	uint32_t nRead;

	SetFilePointer( hFile, 0, NULL, FILE_BEGIN );

	uint8_t pMagic[ 8 ];
	if ( ! ReadFile( hFile, pMagic, sizeof( pMagic ), (LPDWORD)&nRead, NULL ) || nRead != sizeof( pMagic ) )
		return false;

	if ( memcmp( pMagic, "AT&TFORM", sizeof( pMagic ) ) != 0 )
		return false;

	// Document size (MSB)
	uint32_t nFileSize;
	if ( ! ReadFile( hFile, &nFileSize, sizeof( nFileSize ), (LPDWORD)&nRead, NULL ) || nRead != sizeof( nFileSize ) )
		return false;
	nFileSize = _byteswap_ulong( nFileSize ) + sizeof( pMagic ) + sizeof( nFileSize );
	const uint32_t nRealFileSize = GetFileSize( hFile, NULL );
	if ( nRealFileSize < nFileSize )
		return false;

	uint8_t pType[ 8 ];
	if ( ! ReadFile( hFile, pType, sizeof( pType ), (LPDWORD)&nRead, NULL ) || nRead != sizeof( pType ) )
		return false;

	uint16_t nPages = 0, nWidth = 0, nHeight = 0, nDPI = 0, nVersion = 0;

	if ( memcmp( pType, "DJVMDIRM", sizeof( pType ) ) == 0 )
	{
		// Multi-page document

		// Skip size
		SetFilePointer( hFile, 4, NULL, FILE_CURRENT );

		uint8_t nFlags;
		if ( ! ReadFile( hFile, &nFlags, sizeof( nFlags ), (LPDWORD)&nRead, NULL ) || nRead != sizeof( nFlags ) )
			return false;
		const bool bBundled = ( ( nFlags & 0x80 ) != 0 );

		// Files count (MSB)
		uint16_t nFiles;
		if ( ! ReadFile( hFile, &nFiles, sizeof( nFiles ), (LPDWORD)&nRead, NULL ) || nRead != sizeof( nFiles ) )
			return false;
		nFiles = _byteswap_ushort( nFiles );

		// Skip offsets array
		if ( bBundled )
			SetFilePointer( hFile, 4 * nFiles, NULL, FILE_CURRENT );

		// BZZ-encoded
		//for ( WORD i = 0; i < nFiles; ++i )
		//{
		//}

		// TODO: Implement DjVU-file correct page detection
	}
	else if ( memcmp( pType, "DJVUINFO", sizeof( pType ) ) == 0 )
	{
		// Single-page document

		// Skip size
		SetFilePointer( hFile, 4, NULL, FILE_CURRENT );

		// Image width (MSB)
		if ( ! ReadFile( hFile, &nWidth, sizeof( nWidth ), (LPDWORD)&nRead, NULL ) || nRead != sizeof( nWidth ) )
			return false;
		nWidth = _byteswap_ushort( nWidth );

		// Image height (MSB)
		if ( ! ReadFile( hFile, &nHeight, sizeof( nHeight ), (LPDWORD)&nRead, NULL ) || nRead != sizeof( nHeight ) )
			return false;
		nHeight = _byteswap_ushort( nHeight );

		// Version
		if ( ! ReadFile( hFile, &nVersion, sizeof( nVersion ), (LPDWORD)&nRead, NULL ) || nRead != sizeof( nVersion ) )
			return false;

		// DPI (LSB)
		if ( ! ReadFile( hFile, &nDPI, sizeof( nDPI ), (LPDWORD)&nRead, NULL ) || nRead != sizeof( nDPI ) )
			return false;
	}
	else
		return false;

	const bool bBook = ( nWidth == 0 && nHeight == 0 );
	CAutoPtr< CXMLElement > pXML( new CXMLElement( NULL, bBook ? L"wordprocessing" : L"image" ) );
	if ( ! pXML )
		return true;

	pXML->AddAttribute( bBook ? L"format" : L"description", L"Lizardtech DjVu" );

	if ( nPages > 1 )
	{
		std::wstring strPages;
		strPages = std::format( L"{}",  nPages  );
		pXML->AddAttribute( L"pages", strPages.c_str() );
	}
	if ( nWidth )
	{
		std::wstring strWidth;
		strWidth = std::format( L"{}",  nWidth  );
		pXML->AddAttribute( L"width", strWidth.c_str() );
	}
	if ( nHeight )
	{
		std::wstring strHeight;
		strHeight = std::format( L"{}",  nHeight  );
		pXML->AddAttribute( L"height", strHeight.c_str() );
	}

	LibraryBuilder.SubmitMetadata( nIndex, bBook ? CSchema::uriDocument : CSchema::uriImage, pXML.Detach() );
	return true;
}
