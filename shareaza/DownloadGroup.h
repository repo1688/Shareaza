#pragma once

class CDownload;

namespace tinyxml2 { class XMLElement; }


class CDownloadGroup
{
// Construction
public:
	CDownloadGroup(const wchar_t* szName = nullptr, const bool bTemporary = false);
	virtual ~CDownloadGroup();

// Attributes
protected:
	std::list< CDownload* >	m_pDownloads;		// List of linked downloads

	// Temporary group: TRI_UNKNOWN	- Persistent group;
	//                  TRI_FALSE	- Temporary group, not completed yet;
	//                  TRI_TRUE	- Temporary group, feel free to delete.
	TRISTATE			m_bTemporary;

public:
	std::wstring				m_sName;			// Group name
	std::wstring				m_sSchemaURI;		// Default schema (used to fill filters list)
	std::wstring				m_sFolder;			// Folder for completed downloads
	std::list< std::wstring >	m_pFilters;			// Filters list
	bool				m_bRemoteSelected;	// Active(selected) group for Remote Interface
	bool				m_bTorrent;			// Filter BitTorrent downloads

// Operations
public:
	void		Add(CDownload* pDownload);
	void		Remove(CDownload* pDownload);
	void		Clear();
	bool		Link(CDownload* pDownload);
	void		AddFilter(const std::wstring& strFilter);
	void		RemoveFilter(const std::wstring& strFilter);
	void		SetSchema(const wchar_t* pszURI, bool bRemoveOldFilters = false);
	void		SetFolder(const wchar_t* pszFolder);
	void		ToXML(tinyxml2::XMLElement* pNode) const;
	bool		FromXML(const tinyxml2::XMLElement* pNode);
	void		SetDefaultFilters();	// Load file extensions from schema

// Inlines
public:
	const std::list< CDownload* >& GetList() const { return m_pDownloads; }

	inline bool Contains(CDownload* pDownload) const
	{
		return std::find( m_pDownloads.begin(), m_pDownloads.end(), pDownload ) != m_pDownloads.end();
	}

	inline intptr_t GetCount() const
	{
		return m_pDownloads.size();
	}
};
