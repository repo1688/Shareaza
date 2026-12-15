#pragma once

class CXMLElement;

#pragma pack(1)

typedef struct
{
	char cID[4];							// should equal 'MAC '
	unsigned __int16 nVersion;				// version number * 1000 (3.81 = 3810)
	unsigned __int16 nCompressionLevel;		// the compression level
	unsigned __int16 nFormatFlags;			// any format flags (for future use)
	unsigned __int16 nChannels;				// the number of channels (1 or 2)
	unsigned __int32 nSampleRate;			// the sample rate (typically 44100)
	unsigned __int32 nHeaderBytes;			// the bytes after the MAC header that compose the WAV header
	unsigned __int32 nTerminatingBytes;		// the bytes after that raw data (for extended info)
	unsigned __int32 nTotalFrames;			// the number of frames in the file
	unsigned __int32 nFinalFrameBlocks;		// the number of samples in the final frame

	// That data are optional their availability is stored in the nFormatFlags
	// Anyway, we suppose that at least 2 __int32's are required for the plain audio :)
	unsigned __int32 nPeakLevel;
	unsigned __int32 nSeekElements;
} APE_HEADER;

#define APE2_VERSION 3980

typedef struct
{
	char cID[4];                             // should equal 'MAC '
	unsigned __int16 nVersion;               // version number * 1000 (3.81 = 3810)
	unsigned __int16 nPadding;               // padding/reserved (always empty)
	unsigned __int32 nDescriptorBytes;       // the number of descriptor bytes (allows later expansion of this header)
	unsigned __int32 nHeaderBytes;           // the number of header APE_HEADER bytes
	unsigned __int32 nSeekTableBytes;        // the number of bytes of the seek table
	unsigned __int32 nHeaderDataBytes;       // the number of header data bytes (from original file)
	unsigned __int32 nAPEFrameDataBytes;     // the number of bytes of APE frame data
	unsigned __int32 nAPEFrameDataBytesHigh; // the high order number of APE frame data bytes
	unsigned __int32 nTerminatingDataBytes;  // the terminating data of the file (not including tag data)
	char cFileMD5[16];                       // the MD5 hash of the file
	unsigned __int16 nCompressionLevel;      // the compression level
	unsigned __int16 nFormatFlags;           // any format flags (for future use)
	unsigned __int32 nBlocksPerFrame;        // the number of audio blocks in one frame
	unsigned __int32 nFinalFrameBlocks;      // the number of audio blocks in the final frame
	unsigned __int32 nTotalFrames;           // the number of frames in the file
	unsigned __int16 nBitsPerSample;         // the bits per sample (typically 16)
	unsigned __int16 nChannels;              // the number of channels (1 or 2)
	unsigned __int32 nSampleRate;            // the sample rate (typically 44100)
} APE_HEADER_NEW;

typedef struct
{
	char cID[8];			// should equal 'APETAGEX'
	int nVersion;			// equals CURRENT_APE_TAG_VERSION
	int nSize;				// the complete size of the tag, including this footer
	int nFields;			// the number of fields in the tag
	int nFlags;				// the tag flags (none currently defined)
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
	bool		ReadFLVVariable(HANDLE hFile, DWORD& nRemaning, VARIANT& varData, CXMLElement* pXML = NULL);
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

	bool		ReadCollection(DWORD nIndex, LPCTSTR pszPath);

	bool		ReadCHM(DWORD nIndex, HANDLE hFile, LPCTSTR pszPath);

	bool		ReadTorrent(DWORD nIndex, HANDLE hFile, LPCTSTR pszPath);

	bool		ReadDJVU(DWORD nIndex, HANDLE hFile);
};
