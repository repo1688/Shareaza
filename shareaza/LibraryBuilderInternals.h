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
	void			SetString( const CString& s )	{ m_nType = typeString; m_sString = s; }

	bool			IsString() const			{ return m_nType == typeString; }
	bool			IsEmpty() const				{ return m_nType == typeEmpty; }
	bool			StringEquals( LPCTSTR psz ) const
	{
		return m_nType == typeString && m_sString.CompareNoCase( psz ) == 0;
	}

	// Mirrors CComVariant::ChangeType(VT_UI4) followed by .ulVal.
	bool			ToUInt32( DWORD& nOut ) const
	{
		switch ( m_nType )
		{
		case typeDouble:	nOut = (DWORD)m_fDouble; return true;
		case typeBool:		nOut = m_bBool ? 0xFFFFFFFFu : 0u; return true;	// VARIANT_TRUE(-1) -> ULONG_MAX
		case typeString:	nOut = (DWORD)_tcstoul( m_sString, NULL, 10 ); return true;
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
		case typeString:	fOut = _tcstod( m_sString, NULL ); return true;
		default:			return false;
		}
	}

	CString			ToString() const
	{
		CString s;
		switch ( m_nType )
		{
		case typeDouble:	s.Format( _T("%g"), m_fDouble ); break;
		case typeBool:		s = m_bBool ? _T("-1") : _T("0"); break;
		case typeString:	s = m_sString; break;
		default:			break;
		}
		return s;
	}

private:
	Type			m_nType;
	double			m_fDouble;
	bool			m_bBool;
	CString			m_sString;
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
	DWORD		dwMicroSecPerFrame;	// frame display rate (or 0L)
	DWORD		dwMaxBytesPerSec;	// max. transfer rate
	DWORD		dwPaddingGranularity;	// pad to multiples of this
												// size; normally 2K.
	DWORD		dwFlags;		// the ever-present flags
	DWORD		dwTotalFrames;		// # frames in file
	DWORD		dwInitialFrames;
	DWORD		dwStreams;
	DWORD		dwSuggestedBufferSize;

	DWORD		dwWidth;
	DWORD		dwHeight;

	DWORD		dwReserved[4];
} AVI_HEADER;

#pragma pack()

class CLibraryBuilderInternals
{
// Operations
public:
	bool		ExtractMetadata(DWORD nIndex, const CString& strPath, HANDLE hFile);

	// Windows properties
	bool		ExtractProperties(DWORD nIndex, const CString& strPath);

// Implementation
private:
	// MP3
	bool		ReadMP3Frames(DWORD nIndex, HANDLE hFile);
	bool		ScanMP3Frame(CXMLElement* pXML, HANDLE hFile, DWORD nIgnore);

	// Module Version
	bool		ReadVersion(DWORD nIndex, LPCTSTR pszPath);
	bool		CopyVersionField(CXMLElement* pXML, LPCTSTR pszAttribute, BYTE* pBuffer, LPCTSTR pszKey, DWORD nLangId, bool bCommaToDot = false);
	CString		GetVersionKey(BYTE* pBuffer, LPCTSTR pszKey, DWORD nLangId);
	DWORD		GetBestLanguageId(LPVOID pBuffer);
	bool		GetLanguageId(LPVOID pBuffer, UINT nSize, WORD nLangId, DWORD &nId, bool bOnlyPrimary = false);

	// Module Manifest Validation
	bool		ValidateManifest(LPCTSTR pszPath);

	// Windows Installer
	bool		ReadMSI(DWORD nIndex, LPCTSTR pszPath);
	CString		GetSummaryField(MSIHANDLE hSummaryInfo, UINT nProperty);

	// General Media
	bool		ReadFLV(DWORD nIndex, HANDLE hFile);
	bool		ReadFLVVariable(HANDLE hFile, DWORD& nRemaning, CFlvValue& varData, CXMLElement* pXML = NULL);
	bool		ReadFLVDouble(HANDLE hFile, DWORD& nRemaning, double& dValue);
	bool		ReadFLVBool(HANDLE hFile, DWORD& nRemaning, bool& bValue);
	bool		ReadFLVString(HANDLE hFile, DWORD& nRemaning, BOOL bLong, CStringA& strValue);
	bool		ReadFLVEMCA(HANDLE hFile, DWORD& nRemaning, CXMLElement* pXML = NULL);

	bool		ReadASF(DWORD nIndex, HANDLE hFile);

	bool		ReadAVI(DWORD nIndex, HANDLE hFile);

	bool		ReadMPEG(DWORD nIndex, HANDLE hFile);

	bool		ReadOGG(DWORD nIndex, HANDLE hFile);
	BYTE*		ReadOGGPage(HANDLE hFile, DWORD& nBuffer, BYTE nFlags, DWORD nSequence, DWORD nMinSize = 0);
	bool		ReadOGGString(BYTE*& pOGG, DWORD& nOGG, CString& str);

	bool		ReadAPE(DWORD nIndex, HANDLE hFile, bool bPreferFooter);

	bool		ReadPDF(DWORD nIndex, HANDLE hFile, LPCTSTR pszPath);
	CString		ReadPDFLine(HANDLE hFile, bool bReverse, bool bComplex = false, bool bSplitter = true);
	CString		DecodePDFText(CString strInput);

	bool		ReadCHM(DWORD nIndex, HANDLE hFile, LPCTSTR pszPath);

	bool		ReadTorrent(DWORD nIndex, HANDLE hFile, LPCTSTR pszPath);

	bool		ReadDJVU(DWORD nIndex, HANDLE hFile);
};
