

#pragma once

// Phase 3: CMap<CString, FILETIME> → std::map（CString 有 operator<，FILETIME 默认比较）
typedef std::map< std::wstring, FILETIME > CMapStringToFILETIME;

class CShareazaFile : public CComObject
{
public:
	CShareazaFile();
	CShareazaFile(const CShareazaFile& pFile);
	CShareazaFile& operator=(const CShareazaFile& pFile);

	std::wstring				m_sName;	// Filename only
	QWORD				m_nSize;	/* Size if any
									 (there is no size if it equal to 0 or SIZE_UNKNOWN)
									*/
	QWORD               m_nBitrate;  // Non random download speed
	Hashes::Sha1Hash	m_oSHA1;	// SHA1 (Base32)
	Hashes::TigerHash	m_oTiger;	// TigerTree Root Hash (Base32)
	Hashes::Ed2kHash	m_oED2K;	// ED2K (MD4, Base16)
	Hashes::BtHash		m_oBTH;		// BitTorrent Info Hash (Base32)
	Hashes::Md5Hash		m_oMD5;		// MD5 (Base16)
	std::wstring				m_sPath;	/* Use:
									 CShareazaURL : Path part of URL
									 CLibraryFile : Local path without filename
									 CBTFile      : Relative path inside .torrent
									 CDownload    : Path of .sd-file
									 CUploadFile  : Path of requested file
									*/
	std::wstring				m_sURL;		// Host if any

	// Returns "urn:bitprint:SHA1.TIGER", "urn:sha1:SHA1" or "urn:tree:tiger/:TIGER" only (else empty string)
	std::wstring GetBitprint() const;

	// Returns any available URNs
	std::wstring GetURN() const;
	std::wstring GetShortURN() const;

	// Returns "sha1_SHA1", "ttr_TIGER" etc.
	std::wstring GetFilename() const;

	// Returns "http://nAddress:nPort/uri-res/N2R?{SHA1|TIGER|ED2K|MD5|BTH}"
	std::wstring GetURL(const IN_ADDR& nAddress, uint16_t nPort) const;
	std::wstring GetURL(const IN6_ADDR& nAddress, uint16_t nPort) const;
	std::wstring GetURL(std::wstring sAddress, uint16_t nPort) const;

	// Split string of URLs delimited by commas to URL list
	bool SplitStringToURLs(const wchar_t* pszURLs, CMapStringToFILETIME& oUrls) const;

	// Are files sufficient equal?
	bool operator==(const CShareazaFile& pFile) const;

	// Are files sufficient unequal? (i.e. has diffrent sizes or hashes)
	bool operator!=(const CShareazaFile& pFile) const;

	// Are some of hashes present?
	inline bool HasHash() const
	{
		return m_oSHA1 || m_oTiger || m_oED2K || m_oBTH || m_oMD5;
	}
	
	// Printable file size
	inline QWORD GetSize() const throw()
	{
		return ( ( m_nSize == SIZE_UNKNOWN ) ? 0 : m_nSize );
	}

	// Get file name suitable for searching
	virtual std::wstring GetSearchName() const
	{
		std::wstring sName = m_sName;
		ToLower( sName );
		return sName;
	}
};
