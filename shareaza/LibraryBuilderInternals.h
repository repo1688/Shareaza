#pragma once

class CXMLElement;

class CLibraryBuilderInternals
{
// Attributes
private:
	static LPCTSTR	pszID3Genre[];

// Operations
public:
	int			LookupID3v1Genre(const CString& strGenre) const;
	bool		ExtractMetadata(DWORD nIndex, const CString& strPath, HANDLE hFile);

	// Windows properties
	bool		ExtractProperties(DWORD nIndex, const CString& strPath);

// Implementation
private:
	// ID3v1 and ID3v2 and MP3
	bool		ReadID3v1(DWORD nIndex, HANDLE hFile);
	bool		CopyID3v1Field(CXMLElement* pXML, LPCTSTR pszAttribute, CString strValue);
	bool		ReadID3v2(DWORD nIndex, HANDLE hFile);
	bool		CopyID3v2Field(CXMLElement* pXML, LPCTSTR pszAttribute, BYTE* pBuffer, DWORD nLength, bool bSkipLanguage = false);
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
