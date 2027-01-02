#pragma once

#include "SharedFile.h"

class CLibrary;
class CQuerySearch;

namespace tinyxml2 { class XMLElement; }

#define FILE_HASH_SIZE	512
inline uint32_t FileIndex(const uint8_t* pHash)
{
	return (uint32_t)( ( (uint16_t)pHash[ 0 ] | ( (uint16_t)pHash[ 1 ] << 8 ) ) & 511 );
}


class CLibraryMaps : public CComObject
{

public:
	CLibraryMaps();
	virtual ~CLibraryMaps();

	const std::unordered_map< uint32_t, CLibraryFile* >&	GetFiles() const { return m_pIndexMap; }
	intptr_t			GetFileCount() const { return m_pIndexMap.size(); }
	intptr_t			GetNameCount() const { return m_pNameMap.size(); }
	intptr_t			GetPathCount() const { return m_pPathMap.size(); }
	void			GetStatistics(uint32_t* pnFiles, uint64_t* pnVolume);

	CLibraryFile*	LookupFile(uint32_t nIndex, bool bSharedOnly = false, bool bAvailableOnly = false) const;
	CLibraryFile*	LookupFileByName(const wchar_t* pszName, uint64_t nSize, bool bSharedOnly = false, bool bAvailableOnly = false) const;
	CLibraryFile*	LookupFileByPath(const wchar_t* pszPath, bool bSharedOnly = false, bool bAvailableOnly = false) const;
	CLibraryFile*	LookupFileByURN(const wchar_t* pszURN, bool bSharedOnly = false, bool bAvailableOnly = false) const;
	CLibraryFile*	LookupFileByHash(const CShareazaFile* pFilter, bool bSharedOnly = false, bool bAvailableOnly = false) const;
	CFileList*		LookupFilesByHash(const CShareazaFile* pFilter, bool bSharedOnly = false, bool bAvailableOnly = false, int32_t nMaximum = 1) const;
	CLibraryFile*	LookupFileBySHA1(const Hashes::Sha1Hash& oSHA1, bool bSharedOnly = false, bool bAvailableOnly = false) const;
	CLibraryFile*	LookupFileByTiger(const Hashes::TigerHash& oTiger, bool bSharedOnly = false, bool bAvailableOnly = false) const;
	CLibraryFile*	LookupFileByED2K(const Hashes::Ed2kHash& oED2K, bool bSharedOnly = false, bool bAvailableOnly = false) const;
	CLibraryFile*	LookupFileByBTH(const Hashes::BtHash& oBTH, bool bSharedOnly = false, bool bAvailableOnly = false) const;
	CLibraryFile*	LookupFileByMD5(const Hashes::Md5Hash& oMD5, bool bSharedOnly = false, bool bAvailableOnly = false) const;

protected:
	typedef std::unordered_map< uint32_t, CLibraryFile* > CIndexMap;
	typedef std::unordered_map< std::wstring, CLibraryFile*, StringHashI, StringEqualI > CFileMap;

	CIndexMap			m_pIndexMap;
	CFileMap			m_pNameMap;
	CFileMap			m_pPathMap;
	CLibraryFile*		m_pSHA1Map[ FILE_HASH_SIZE ];
	CLibraryFile*		m_pTigerMap[ FILE_HASH_SIZE ];
	CLibraryFile*		m_pED2KMap[ FILE_HASH_SIZE ];
	CLibraryFile*		m_pBTHMap[ FILE_HASH_SIZE ];
	CLibraryFile*		m_pMD5Map[ FILE_HASH_SIZE ];
	CFileList			m_pDeleted;
	uint32_t				m_nNextIndex;
	uint32_t				m_nFiles;
	uint64_t				m_nVolume;

	void			Clear();
	uint32_t			AllocateIndex();
	void			OnFileAdd(CLibraryFile* pFile);
	void			OnFileRemove(CLibraryFile* pFile);
	void			CullDeletedFiles(CLibraryFile* pMatch);
	CFileList*		Browse(int32_t nMaximum) const;
	CFileList*		WhatsNew(const CQuerySearch* pSearch, int32_t nMaximum) const;
	void			ToXML(tinyxml2::XMLElement* pRoot);
	bool			FromXML(const tinyxml2::XMLElement* pRoot);

	friend class CLibrary;
	friend class CLibraryBuilder;
};

extern CLibraryMaps LibraryMaps;
