#pragma once

class CXMLElement;

// Lightweight VARIANT replacement for FLV metadata parsing.
// Holds a double, a boolean or a string; no COM/OLE dependency (no BSTR,
// no VariantChangeType, no SysAllocString).
class CFlvValue
{
public:
	enum Type { typeEmpty, typeDouble, typeBool, typeString };

	CFlvValue() : m_nType( typeEmpty ), m_fDouble( 0 ), m_bBool( false ) {}

	void			SetDouble( double f )		{ m_nType = typeDouble; m_fDouble = f; }
	void			SetBool( bool b )			{ m_nType = typeBool; m_bBool = b; }
	void			SetString( const std::wstring& s )	{ m_nType = typeString; m_sString = s; }

	bool			IsString() const			{ return m_nType == typeString; }
	bool			IsEmpty() const				{ return m_nType == typeEmpty; }
	bool			StringEquals( const wchar_t* psz ) const
	{
		return m_nType == typeString && _wcsicmp( m_sString.c_str(), psz ) == 0;
	}

	// Mirrors CComVariant::ChangeType(VT_UI4) followed by .ulVal.
	bool			ToUInt32( uint32_t& nOut ) const
	{
		switch ( m_nType )
		{
		case typeDouble:	nOut = (uint32_t)m_fDouble; return true;
		case typeBool:		nOut = m_bBool ? 0xFFFFFFFFu : 0u; return true;	// VARIANT_TRUE(-1) -> ULONG_MAX
		case typeString:	nOut = (uint32_t)_tcstoul( m_sString.c_str(), NULL, 10 ); return true;
		default:			return false;
		}
	}

	// Mirrors CComVariant::ChangeType(VT_R8) followed by .dblVal.
	bool			ToDouble( double& fOut ) const
	{
		switch ( m_nType )
		{
		case typeDouble:	fOut = m_fDouble; return true;
		case typeBool:		fOut = m_bBool ? -1.0 : 0.0; return true;	// VARIANT_TRUE == -1
		case typeString:	fOut = _tcstod( m_sString.c_str(), NULL ); return true;
		default:			return false;
		}
	}

	std::wstring			ToString() const
	{
		std::wstring s;
		switch ( m_nType )
		{
		case typeDouble:	s = std::format( L"{:g}",  m_fDouble  ); break;
		case typeBool:		s = m_bBool ? L"-1" : L"0"; break;
		case typeString:	s = m_sString; break;
		default:			break;
		}
		return s;
	}

private:
	Type			m_nType;
	double			m_fDouble;
	bool			m_bBool;
	std::wstring			m_sString;
};

#pragma pack(1)

typedef struct
{
	char cID[4];							// should equal 'MAC '
	uint16_t nVersion;				// version number * 1000 (3.81 = 3810)
	uint16_t nCompressionLevel;		// the compression level
	uint16_t nFormatFlags;			// any format flags (for future use)
	uint16_t nChannels;				// the number of channels (1 or 2)
	uint32_t nSampleRate;			// the sample rate (typically 44100)
	uint32_t nHeaderBytes;			// the bytes after the MAC header that compose the WAV header
	uint32_t nTerminatingBytes;		// the bytes after that raw data (for extended info)
	uint32_t nTotalFrames;			// the number of frames in the file
	uint32_t nFinalFrameBlocks;		// the number of samples in the final frame

	// That data are optional their availability is stored in the nFormatFlags
	// Anyway, we suppose that at least 2 __int32's are required for the plain audio :)
	uint32_t nPeakLevel;
	uint32_t nSeekElements;
} APE_HEADER;

#define APE2_VERSION 3980

typedef struct
{
	char cID[4];                             // should equal 'MAC '
	uint16_t nVersion;               // version number * 1000 (3.81 = 3810)
	uint16_t nPadding;               // padding/reserved (always empty)
	uint32_t nDescriptorBytes;       // the number of descriptor bytes (allows later expansion of this header)
	uint32_t nHeaderBytes;           // the number of header APE_HEADER bytes
	uint32_t nSeekTableBytes;        // the number of bytes of the seek table
	uint32_t nHeaderDataBytes;       // the number of header data bytes (from original file)
	uint32_t nAPEFrameDataBytes;     // the number of bytes of APE frame data
	uint32_t nAPEFrameDataBytesHigh; // the high order number of APE frame data bytes
	uint32_t nTerminatingDataBytes;  // the terminating data of the file (not including tag data)
	char cFileMD5[16];                       // the MD5 hash of the file
	uint16_t nCompressionLevel;      // the compression level
	uint16_t nFormatFlags;           // any format flags (for future use)
	uint32_t nBlocksPerFrame;        // the number of audio blocks in one frame
	uint32_t nFinalFrameBlocks;      // the number of audio blocks in the final frame
	uint32_t nTotalFrames;           // the number of frames in the file
	uint16_t nBitsPerSample;         // the bits per sample (typically 16)
	uint16_t nChannels;              // the number of channels (1 or 2)
	uint32_t nSampleRate;            // the sample rate (typically 44100)
} APE_HEADER_NEW;

typedef struct
{
	char cID[8];			// should equal 'APETAGEX'
	int32_t nVersion;			// equals CURRENT_APE_TAG_VERSION
	int32_t nSize;				// the complete size of the tag, including this footer
	int32_t nFields;			// the number of fields in the tag
	int32_t nFlags;				// the tag flags (none currently defined)
	char cReserved[8];		// reserved for later use
} APE_TAG_FOOTER;

typedef struct
{
	uint32_t		dwMicroSecPerFrame;	// frame display rate (or 0L)
	uint32_t		dwMaxBytesPerSec;	// max. transfer rate
	uint32_t		dwPaddingGranularity;	// pad to multiples of this
												// size; normally 2K.
	uint32_t		dwFlags;		// the ever-present flags
	uint32_t		dwTotalFrames;		// # frames in file
	uint32_t		dwInitialFrames;
	uint32_t		dwStreams;
	uint32_t		dwSuggestedBufferSize;

	uint32_t		dwWidth;
	uint32_t		dwHeight;

	uint32_t		dwReserved[4];
} AVI_HEADER;

#pragma pack()

class CLibraryBuilderInternals
{
// Operations
public:
	bool		ExtractMetadata(uint32_t nIndex, const std::wstring& strPath, HANDLE hFile);

	// Windows properties
	bool		ExtractProperties(uint32_t nIndex, const std::wstring& strPath);

// Implementation
private:
	// MP3
	bool		ReadMP3Frames(uint32_t nIndex, HANDLE hFile);
	bool		ScanMP3Frame(CXMLElement* pXML, HANDLE hFile, uint32_t nIgnore);

	// Module Version
	bool		ReadVersion(uint32_t nIndex, const wchar_t* pszPath);
	bool		CopyVersionField(CXMLElement* pXML, const wchar_t* pszAttribute, uint8_t* pBuffer, const wchar_t* pszKey, uint32_t nLangId, bool bCommaToDot = false);
	std::wstring		GetVersionKey(uint8_t* pBuffer, const wchar_t* pszKey, uint32_t nLangId);
	uint32_t		GetBestLanguageId(LPVOID pBuffer);
	bool		GetLanguageId(LPVOID pBuffer, UINT nSize, uint16_t nLangId, uint32_t &nId, bool bOnlyPrimary = false);

	// Module Manifest Validation
	bool		ValidateManifest(const wchar_t* pszPath);

	// Windows Installer
	bool		ReadMSI(uint32_t nIndex, const wchar_t* pszPath);
	std::wstring		GetSummaryField(MSIHANDLE hSummaryInfo, UINT nProperty);

	// General Media
	bool		ReadFLV(uint32_t nIndex, HANDLE hFile);
	bool		ReadFLVVariable(HANDLE hFile, uint32_t& nRemaning, CFlvValue& varData, CXMLElement* pXML = NULL);
	bool		ReadFLVDouble(HANDLE hFile, uint32_t& nRemaning, double& dValue);
	bool		ReadFLVBool(HANDLE hFile, uint32_t& nRemaning, bool& bValue);
	bool		ReadFLVString(HANDLE hFile, uint32_t& nRemaning, BOOL bLong, std::string& strValue);
	bool		ReadFLVEMCA(HANDLE hFile, uint32_t& nRemaning, CXMLElement* pXML = NULL);

	bool		ReadASF(uint32_t nIndex, HANDLE hFile);

	bool		ReadAVI(uint32_t nIndex, HANDLE hFile);

	bool		ReadMPEG(uint32_t nIndex, HANDLE hFile);

	bool		ReadOGG(uint32_t nIndex, HANDLE hFile);
	uint8_t*		ReadOGGPage(HANDLE hFile, uint32_t& nBuffer, uint8_t nFlags, uint32_t nSequence, uint32_t nMinSize = 0);
	bool		ReadOGGString(uint8_t*& pOGG, uint32_t& nOGG, std::wstring& str);

	bool		ReadAPE(uint32_t nIndex, HANDLE hFile, bool bPreferFooter);

	bool		ReadPDF(uint32_t nIndex, HANDLE hFile, const wchar_t* pszPath);
	std::wstring		ReadPDFLine(HANDLE hFile, bool bReverse, bool bComplex = false, bool bSplitter = true);
	std::wstring		DecodePDFText(std::wstring strInput);

	bool		ReadCHM(uint32_t nIndex, HANDLE hFile, const wchar_t* pszPath);

	bool		ReadTorrent(uint32_t nIndex, HANDLE hFile, const wchar_t* pszPath);

	bool		ReadDJVU(uint32_t nIndex, HANDLE hFile);
};
