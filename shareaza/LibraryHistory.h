#pragma once

#include "ShareazaFile.h"

class CDownload;
class CLibraryRecent;
class CLibraryFile;

namespace tinyxml2 { class XMLElement; }


class CLibraryHistory
{
public:
	CLibraryHistory();
	~CLibraryHistory();

	struct sTorrentDetails
	{
		std::wstring			m_sName;
		std::wstring			m_sPath;
		Hashes::BtHash  m_oBTH;
		uint32_t			m_tLastSeeded;
		uint64_t			m_nUploaded;
		uint64_t			m_nDownloaded;
	};

	sTorrentDetails	LastSeededTorrent;		// Most recently seeded torrent (for home page button)
	sTorrentDetails	LastCompletedTorrent;	// Most recently completed torrent that didn't reach 100% ratio

	const std::list< CLibraryRecent* >& GetList() const { return m_pList; }
	intptr_t			GetCount() const;
	void			Clear();

	bool			Check(CLibraryRecent* pRecent, int32_t nScope = 0) const;
    void			Add(const wchar_t* pszPath, const CDownload* pDownload = nullptr);
	void			Submit(CLibraryFile* pFile);
	void			OnFileDelete(CLibraryFile* pFile);
	void			ToXML(tinyxml2::XMLElement* pNode);
	bool			FromXML(const tinyxml2::XMLElement* pNode);

protected:
	std::list< CLibraryRecent* > m_pList;

	CLibraryRecent*	GetByPath(const wchar_t* pszPath) const;
	void			Prune();
};


class CLibraryRecent
{
public:
	std::chrono::system_clock::time_point					m_tAdded;
	CLibraryFile*				m_pFile;
	std::wstring						m_sSources;
	std::wstring						m_sPath;
    Hashes::Sha1ManagedHash		m_oSHA1;
    Hashes::TigerManagedHash	m_oTiger;
    Hashes::Md5ManagedHash		m_oMD5;
    Hashes::Ed2kManagedHash		m_oED2K;
    Hashes::BtManagedHash		m_oBTH;

protected:
	CLibraryRecent();
	CLibraryRecent(const wchar_t* pszPath, const CDownload* pDownload = nullptr);

	void	RunVerify(CLibraryFile* pFile);
	void	ToXML(tinyxml2::XMLElement* pNode) const;
	bool	FromXML(const tinyxml2::XMLElement* pNode);

	friend class CLibraryHistory;
};

extern CLibraryHistory LibraryHistory;
