

#pragma once

// Source URL -> last-seen time map (native chrono time_point).
using SourceSeenMap = std::map< std::wstring, std::chrono::system_clock::time_point >;

class CShareazaFile : public CComObject
{
public:
	CShareazaFile();
	CShareazaFile(const CShareazaFile& pFile);
	CShareazaFile& Assign(const CShareazaFile& pFile);

	std::wstring				m_sName;	// Filename only
	uint64_t				m_nSize;	/* Size if any
									 (there is no size if it equal to 0 or SIZE_UNKNOWN)
									*/
	uint64_t               m_nBitrate;  // Non random download speed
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

	// Returns "sha1_SHA1", "ttr_TIGER" etc.
	std::wstring GetFilename() const;

	// Returns "http://nAddress:nPort/uri-res/N2R?{SHA1|TIGER|ED2K|MD5|BTH}"
	std::wstring GetURL(const in_addr& nAddress, uint16_t nPort) const;
	std::wstring GetURL(const in6_addr& nAddress, uint16_t nPort) const;
	std::wstring GetURL(std::wstring sAddress, uint16_t nPort) const;

	// Split string of URLs delimited by commas to URL list
	bool SplitStringToURLs(const wchar_t* pszURLs, SourceSeenMap& oUrls) const;

	// Are files sufficient equal?
	bool Equals(const CShareazaFile& pFile) const;

	// Are files sufficient unequal? (i.e. has diffrent sizes or hashes)
	

	// Are some of hashes present?
	inline bool HasHash() const
	{
		return m_oSHA1 || m_oTiger || m_oED2K || m_oBTH || m_oMD5;
	}
	
	// Printable file size
	inline uint64_t GetSize() const throw()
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
