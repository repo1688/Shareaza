#pragma once

#include "ShareazaFile.h"
#include "LibraryFolders.h"
#include "Schema.h"

class CDownload;
class CED2K;
class CLibraryRecent;
class CQuerySearch;
class CSharedSource;
class CTigerTree;
class CXMLElement;

namespace tinyxml2 { class XMLElement; }


class CLibraryFile : public CShareazaFile
{

public:
	CLibraryFile(CLibraryFolder* pFolder, const wchar_t* pszName = nullptr);
	virtual ~CLibraryFile();

	CLibraryFile*	m_pNextSHA1;
	CLibraryFile*	m_pNextTiger;
	CLibraryFile*	m_pNextED2K;
	CLibraryFile*	m_pNextBTH;
	CLibraryFile*	m_pNextMD5;
	uint32_t			m_nScanCookie;
	uint32_t			m_nUpdateCookie;
	uint32_t			m_nSelectCookie;
	uint32_t			m_nIndex;
	std::chrono::system_clock::time_point		m_pTime;
	uint64_t			m_nVirtualBase;
	uint64_t			m_nVirtualSize;
	TRISTATE		m_bVerify;
	CSchemaPtr		m_pSchema;
	CXMLElement*	m_pMetadata;
	bool			m_bMetadataAuto;		// Metadata is auto-generated
	std::chrono::system_clock::time_point		m_pMetadataTime;		// Metadata time
	bool			m_bMetadataModified;	// Metadata must be saved
	int32_t				m_nRating;
	std::wstring			m_sComments;
	std::wstring			m_sShareTags;
	uint32_t			m_nUploadsToday;
	uint32_t			m_nUploadsTotal;
	bool			m_bBogus;
	std::list< CSharedSource* >		m_pSources;
	// Search helper variables
	uint32_t			m_nHitsToday;
	uint32_t			m_nHitsTotal;
	uint32_t			m_nSearchCookie;
	uint32_t			m_nSearchWords;
	CLibraryFile*	m_pNextHit;
	bool			m_bNewFile;

	// Get folder path only
	std::wstring			GetFolder() const;
	// Get full path (folder + file name)
	std::wstring			GetPath() const;
	std::wstring			GetSearchName() const;
	CXMLElement*	CreateXML(CXMLElement* pRoot, bool bSharedOnly, XmlType nType) const;
	bool			IsShared(bool bIgnoreOverride = false) const;
	void			SetShared(bool bShared, bool bOverride = false);
	bool			IsPrivateTorrent() const;
	// Get network wide file creation time (seconds, as time())
	uint32_t			GetCreationTime();
	// Set network wide file creation time (seconds, as time())
	bool			CheckFileAttributes(uint64_t nSize, bool bSharedOnly, bool bAvailableOnly) const;
	inline bool		IsSharedOverride() const { return m_bShared != TRI_UNKNOWN; }
	// Is it a real file (i.e. not a ghost file)?
	inline bool		IsAvailable() const { return m_pFolder != nullptr; }
	bool			IsSchemaURI(const wchar_t* pszURI) const;
	bool			IsRated() const;		// File rated (or commented)
	bool			IsHashed() const;		// File fully hashed
	bool			IsNewFile() const;
	bool			IsReadable() const;
	bool			Rename(const wchar_t* pszName);
	bool			Delete(bool bDeleteGhost = false);
	// Get any useful data (i.e. metadata, sources, hashes etc.) from specified file
	bool			AddMetadata(const CLibraryFile* pFile);
	void			UpdateMetadata(const CDownload* pDownload);
	bool			SetMetadata(CXMLElement*& pXML, bool bMerge = false, bool bOverwrite = false);
	bool			MergeMetadata(CXMLElement*& pXML, bool bOverwrite);
	bool			MergeMetadata(const CXMLElement* pXML);
	std::wstring			GetMetadataWords() const;
	void			ModifyMetadata();		// Mark metadata as modified
	CTigerTree*		GetTigerTree();
	CED2K*			GetED2K();
	CSharedSource*	AddAlternateSource(const wchar_t* pszURL, const std::chrono::system_clock::time_point* tSeen = nullptr);
	CSharedSource*	AddAlternateSources(const wchar_t* pszURL);
	std::wstring			GetAlternateSources(std::list< std::wstring >* pState, int32_t nMaximum, PROTOCOLID nProtocol);
	bool			OnVerifyDownload(const CLibraryRecent* pRecent);

	// Adds file data to string array using template. Supported template variables:
	// $meta:name$		- file name
	// $meta:comments$	- file comments
	// $meta:hours$		- hours as decimal from file metadata "minutes" or "seconds" field
	// $meta:minutes$	- minutes as decimal from file metadata "minutes" or "seconds" field
	// $meta:seconds$	- seconds as  decimal from file metadata "minutes" or "seconds" field
	// $meta:time$		- time as string "hours:minutes:seconds" from file metadata "minutes" or "seconds" field
	// $meta:track$		- track as decimal
	// $meta:*$			- other file metadata fields as is
	// $meta:sizebytes$	- file size in bytes
	// $meta:size$		- file size in KB or MB
	// $meta:sha1$		- file SHA1 hash
	// $meta:gnutella$	- file SHA1 link (gnutella://)
	// $meta:tiger$		- file Tiger hash
	// $meta:bitprint$	- file SHA1.Tiger hash
	// $meta:ed2khash$	- file ED2K hash
	// $meta:ed2k$		- file ED2K link (ed2k://|file|)
	// $meta:md5$		- file MD5 hash
	// $meta:btih$		- file BitTorrnet info hash
	// $meta:magnet$	- file magnet-link
	// $meta:number$	- file number in string array
	// Unknown variables will be replaced by "N/A" string.

	inline uint64_t GetBase() const
	{
		return ( m_nVirtualSize ) ? m_nVirtualBase : 0;
	}

	inline uint64_t GetSize() const
	{
		return ( m_nVirtualSize ) ? m_nVirtualSize :
			( ( m_nSize == SIZE_UNKNOWN ) ? 0 : m_nSize );
	}

protected:
	TRISTATE		m_bShared;
	CLibraryFolder*	m_pFolder;		// NULL for Ghost files
	uint32_t			m_tCreateTime;	// Cached network wide file creation time (seconds, as time())

	void			ToXML(tinyxml2::XMLElement* pNode);
	bool			FromXML(const tinyxml2::XMLElement* pNode);
	bool			ThreadScan(uint32_t nScanCookie, uint64_t nSize, const std::chrono::system_clock::time_point* pTime/*, const wchar_t* pszMetaData*/);
	void			OnDelete(bool bDeleteGhost = false, TRISTATE bCreateGhost = TRI_UNKNOWN);
	void			Ghost();

	friend class CLibrary;
	friend class CLibraryFolder;
	friend class CLibraryMaps;

private:
	CLibraryFile(const CLibraryFile& pFile);
};


typedef std::list< CLibraryFile* > CFileList;


struct Earlier
{
	inline bool operator()( const CLibraryFile* _Left, const CLibraryFile* _Right ) const
	{
		return _Left->m_pTime < _Right->m_pTime;
	}
};


class CSharedSource
{
// Construction
public:
	CSharedSource(const wchar_t* pszURL = nullptr, const std::chrono::system_clock::time_point* pTime = nullptr);

// Attributes
public:
	std::wstring		m_sURL;									// The URL
	std::chrono::system_clock::time_point	m_pTime;								// Time last seen

// Operations
public:
	void	ToXML(tinyxml2::XMLElement* pNode) const;
	bool	FromXML(const tinyxml2::XMLElement* pNode);
	void	Freshen(const std::chrono::system_clock::time_point* pTime = nullptr);
	bool	IsExpired(const std::chrono::system_clock::time_point& tNow) const;

};
