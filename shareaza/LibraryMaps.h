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
	INT_PTR			GetFileCount() const { return m_pIndexMap.size(); }
	INT_PTR			GetNameCount() const { return m_pNameMap.size(); }
	INT_PTR			GetPathCount() const { return m_pPathMap.size(); }
	void			GetStatistics(uint32_t* pnFiles, QWORD* pnVolume);

	CLibraryFile*	LookupFile(uint32_t nIndex, BOOL bSharedOnly = FALSE, BOOL bAvailableOnly = FALSE) const;
	CLibraryFile*	LookupFileByName(const wchar_t* pszName, QWORD nSize, BOOL bSharedOnly = FALSE, BOOL bAvailableOnly = FALSE) const;
	CLibraryFile*	LookupFileByPath(const wchar_t* pszPath, BOOL bSharedOnly = FALSE, BOOL bAvailableOnly = FALSE) const;
	CLibraryFile*	LookupFileByURN(const wchar_t* pszURN, BOOL bSharedOnly = FALSE, BOOL bAvailableOnly = FALSE) const;
	CLibraryFile*	LookupFileByHash(const CShareazaFile* pFilter, BOOL bSharedOnly = FALSE, BOOL bAvailableOnly = FALSE) const;
	CFileList*		LookupFilesByHash(const CShareazaFile* pFilter, BOOL bSharedOnly = FALSE, BOOL bAvailableOnly = FALSE, int32_t nMaximum = 1) const;
	CLibraryFile*	LookupFileBySHA1(const Hashes::Sha1Hash& oSHA1, BOOL bSharedOnly = FALSE, BOOL bAvailableOnly = FALSE) const;
	CLibraryFile*	LookupFileByTiger(const Hashes::TigerHash& oTiger, BOOL bSharedOnly = FALSE, BOOL bAvailableOnly = FALSE) const;
	CLibraryFile*	LookupFileByED2K(const Hashes::Ed2kHash& oED2K, BOOL bSharedOnly = FALSE, BOOL bAvailableOnly = FALSE) const;
	CLibraryFile*	LookupFileByBTH(const Hashes::BtHash& oBTH, BOOL bSharedOnly = FALSE, BOOL bAvailableOnly = FALSE) const;
	CLibraryFile*	LookupFileByMD5(const Hashes::Md5Hash& oMD5, BOOL bSharedOnly = FALSE, BOOL bAvailableOnly = FALSE) const;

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
	QWORD				m_nVolume;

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
