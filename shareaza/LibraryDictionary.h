#pragma once

#include "SharedFile.h"

class CQueryHashTable;
class CQuerySearch;


class CLibraryDictionary
{
public:
	CLibraryDictionary();
	virtual ~CLibraryDictionary();

	void					AddFile(const CLibraryFile* pFile);
	void					RemoveFile(const CLibraryFile* pFile);
	void					BuildHashTable();					// Build hash table if needed
	void					Invalidate();						// Force dictionary and hash table to re-build
	const CQueryHashTable*	GetHashTable();
	void					Clear();
	CFileList*				Search(const CQuerySearch* pSearch, int32_t nMaximum = 0, bool bLocal = false, bool bAvailableOnly = true);
	void					Serialize(CArchive& ar, int32_t nVersion);

	INT_PTR					GetWordCount() const { return m_oWordMap.size(); }

private:
	// Phase 3: CMap<CString, CFileList*> → std::map（CString 有 operator<）
	typedef std::map< CString, CFileList* > CWordMap;

	CWordMap			m_oWordMap;
	CQueryHashTable*	m_pTable;
	bool				m_bValid;							// Table is up to date
	DWORD				m_nSearchCookie;

	void					ProcessFile(const CLibraryFile* pFile, bool bAdd, bool bCanUpload);
	void					ProcessPhrase(const CLibraryFile* pFile, const CString& strPhrase, bool bAdd, bool bCanUpload);
	void					ProcessWord(const CLibraryFile* pFile, const CString& strWord, bool bAdd, bool bCanUpload);
};

extern CLibraryDictionary LibraryDictionary;
