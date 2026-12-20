#pragma once

#include "ShareazaFile.h"

class CDownload;
class CLibraryRecent;
class CLibraryFile;


class CLibraryHistory
{
public:
	CLibraryHistory();
	~CLibraryHistory();

	struct sTorrentDetails
	{
		CString			m_sName;
		CString			m_sPath;
		Hashes::BtHash  m_oBTH;
		DWORD			m_tLastSeeded;
		QWORD			m_nUploaded;
		QWORD			m_nDownloaded;
	};

	sTorrentDetails	LastSeededTorrent;		// Most recently seeded torrent (for home page button)
	sTorrentDetails	LastCompletedTorrent;	// Most recently completed torrent that didn't reach 100% ratio

	POSITION		GetIterator() const;
	CLibraryRecent*	GetNext(POSITION& pos) const;
	INT_PTR			GetCount() const;
	void			Clear();

	BOOL			Check(CLibraryRecent* pRecent, int32_t nScope = 0) const;
    void			Add(LPCTSTR pszPath, const CDownload* pDownload = NULL);
	void			Submit(CLibraryFile* pFile);
	void			OnFileDelete(CLibraryFile* pFile);
	void			Serialize(CArchive& ar, int32_t nVersion);

protected:
	CListCompat< CLibraryRecent* > m_pList;

	CLibraryRecent*	GetByPath(LPCTSTR pszPath) const;
	void			Prune();
};


class CLibraryRecent
{
public:
	FILETIME					m_tAdded;
	CLibraryFile*				m_pFile;
	CString						m_sSources;
	CString						m_sPath;
    Hashes::Sha1ManagedHash		m_oSHA1;
    Hashes::TigerManagedHash	m_oTiger;
    Hashes::Md5ManagedHash		m_oMD5;
    Hashes::Ed2kManagedHash		m_oED2K;
    Hashes::BtManagedHash		m_oBTH;

protected:
	CLibraryRecent();
	CLibraryRecent(LPCTSTR pszPath, const CDownload* pDownload = NULL);

	void	RunVerify(CLibraryFile* pFile);
	void	Serialize(CArchive& ar, int32_t nVersion);

	friend class CLibraryHistory;
};

extern CLibraryHistory LibraryHistory;
