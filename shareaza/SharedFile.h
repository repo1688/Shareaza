#pragma once

#include "ShareazaFile.h"
#include "LibraryFolders.h"
#include "Schema.h"

class CDownload;
class CED2K;
class CLibraryDownload;
class CLibraryRecent;
class CQuerySearch;
class CSharedSource;
class CTigerTree;
class CXMLElement;

namespace tinyxml2 { class XMLElement; }


class CLibraryFile : public CShareazaFile
{

public:
	CLibraryFile(CLibraryFolder* pFolder, const wchar_t* pszName = NULL);
	virtual ~CLibraryFile();

	CLibraryFile*	m_pNextSHA1;
	CLibraryFile*	m_pNextTiger;
	CLibraryFile*	m_pNextED2K;
	CLibraryFile*	m_pNextBTH;
	CLibraryFile*	m_pNextMD5;
	uint32_t			m_nScanCookie;
	uint32_t			m_nUpdateCookie;
	uint32_t			m_nSelectCookie;
	uint32_t			m_nListCookie;
	uint32_t			m_nIndex;
	FILETIME		m_pTime;
	QWORD			m_nVirtualBase;
	QWORD			m_nVirtualSize;
	TRISTATE		m_bVerify;
	CSchemaPtr		m_pSchema;
	CXMLElement*	m_pMetadata;
	BOOL			m_bMetadataAuto;		// Metadata is auto-generated
	FILETIME		m_pMetadataTime;		// Metadata time
	BOOL			m_bMetadataModified;	// Metadata must be saved
	int32_t				m_nRating;
	std::wstring			m_sComments;
	std::wstring			m_sShareTags;
	uint32_t			m_nUploadsToday;
	uint32_t			m_nUploadsTotal;
	BOOL			m_bBogus;
	CListCompat< CSharedSource* >		m_pSources;
	// Search helper variables
	uint32_t			m_nHitsToday;
	uint32_t			m_nHitsTotal;
	uint32_t			m_nSearchCookie;
	uint32_t			m_nSearchWords;
	CLibraryFile*	m_pNextHit;
	BOOL			m_bNewFile;

	// Get folder path only
	std::wstring			GetFolder() const;
	// Get full path (folder + file name)
	std::wstring			GetPath() const;
	std::wstring			GetSearchName() const;
	CXMLElement*	CreateXML(CXMLElement* pRoot, BOOL bSharedOnly, XmlType nType) const;
	bool			IsShared(bool bIgnoreOverride = false) const;
	void			SetShared(bool bShared, bool bOverride = false);
	bool			IsPrivateTorrent() const;
	// Get network wide file creation time (seconds, as time())
	uint32_t			GetCreationTime();
	// Set network wide file creation time (seconds, as time())
	BOOL			SetCreationTime(uint32_t tTime);
	BOOL			CheckFileAttributes(QWORD nSize, BOOL bSharedOnly, BOOL bAvailableOnly) const;
	inline BOOL		IsSharedOverride() const { return m_bShared != TRI_UNKNOWN; }
	// Is it a real file (i.e. not a ghost file)?
	inline bool		IsAvailable() const { return m_pFolder != NULL; }
	const CLibraryFolder* GetFolderPtr() const;
	BOOL			IsSchemaURI(const wchar_t* pszURI) const;
	BOOL			IsRated() const;		// File rated (or commented)
	BOOL			IsRatedOnly() const;	// File rated but have no metadata
	BOOL			IsHashed() const;		// File fully hashed
	BOOL			IsNewFile() const;
	BOOL			IsReadable() const;
	BOOL			Rebuild();
	BOOL			Rename(const wchar_t* pszName);
	BOOL			Delete(BOOL bDeleteGhost = FALSE);
	// Get any useful data (i.e. metadata, sources, hashes etc.) from specified file
	BOOL			AddMetadata(const CLibraryFile* pFile);
	void			UpdateMetadata(const CDownload* pDownload);
	BOOL			SetMetadata(CXMLElement*& pXML, BOOL bMerge = FALSE, BOOL bOverwrite = FALSE);
	BOOL			MergeMetadata(CXMLElement*& pXML, BOOL bOverwrite);
	BOOL			MergeMetadata(const CXMLElement* pXML);
	void			ClearMetadata();
	std::wstring			GetMetadataWords() const;
	void			ModifyMetadata();		// Mark metadata as modified
	CTigerTree*		GetTigerTree();
	CED2K*			GetED2K();
	CSharedSource*	AddAlternateSource(const wchar_t* pszURL, const FILETIME* tSeen = NULL);
	CSharedSource*	AddAlternateSources(const wchar_t* pszURL);
	std::wstring			GetAlternateSources(CListCompat< std::wstring >* pState, int32_t nMaximum, PROTOCOLID nProtocol);
	BOOL			OnVerifyDownload(const CLibraryRecent* pRecent);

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
	BOOL			PrepareDoc(const wchar_t* pszTemplate, std::vector< std::wstring >& oDocs) const;

	inline QWORD GetBase() const
	{
		return ( m_nVirtualSize ) ? m_nVirtualBase : 0;
	}

	inline QWORD GetSize() const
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
	BOOL			ThreadScan(uint32_t nScanCookie, QWORD nSize, FILETIME* pTime/*, const wchar_t* pszMetaData*/);
	void			OnDelete(BOOL bDeleteGhost = FALSE, TRISTATE bCreateGhost = TRI_UNKNOWN);
	void			Ghost();

	friend class CLibrary;
	friend class CLibraryFolder;
	friend class CLibraryMaps;

private:
	CLibraryFile(const CLibraryFile& pFile);
	CLibraryFile& operator=(const CLibraryFile& pFile);
};


typedef CListCompat< CLibraryFile* > CFileList;


struct Earlier
{
	inline bool operator()( const CLibraryFile* _Left, const CLibraryFile* _Right ) const
	{
		return CompareFileTime( &_Left->m_pTime, &_Right->m_pTime ) < 0;
	}
};


class CSharedSource
{
// Construction
public:
	CSharedSource(const wchar_t* pszURL = NULL, const FILETIME* pTime = NULL);

// Attributes
public:
	std::wstring		m_sURL;									// The URL
	FILETIME	m_pTime;								// Time last seen

// Operations
public:
	void	ToXML(tinyxml2::XMLElement* pNode) const;
	bool	FromXML(const tinyxml2::XMLElement* pNode);
	void	Freshen(const FILETIME* pTime = NULL);
	BOOL	IsExpired(FILETIME& tNow) const;

};
