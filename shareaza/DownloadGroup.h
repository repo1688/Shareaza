#pragma once

class CDownload;

namespace tinyxml2 { class XMLElement; }


class CDownloadGroup
{
// Construction
public:
	CDownloadGroup(const LPCTSTR szName = NULL, const BOOL bTemporary = FALSE);
	virtual ~CDownloadGroup();

// Attributes
protected:
	CListCompat< CDownload* >	m_pDownloads;		// List of linked downloads

	// Temporary group: TRI_UNKNOWN	- Persistent group;
	//                  TRI_FALSE	- Temporary group, not completed yet;
	//                  TRI_TRUE	- Temporary group, feel free to delete.
	TRISTATE			m_bTemporary;

public:
	CString				m_sName;			// Group name
	CString				m_sSchemaURI;		// Default schema (used to fill filters list)
	CString				m_sFolder;			// Folder for completed downloads
	CListCompat< CString >	m_pFilters;			// Filters list
	int32_t					m_nImage;			// 16x16 group icon
	BOOL				m_bRemoteSelected;	// Active(selected) group for Remote Interface
	BOOL				m_bTorrent;			// Filter BitTorrent downloads

// Operations
public:
	void		Add(CDownload* pDownload);
	void		Remove(CDownload* pDownload);
	void		Clear();
	void		SetCookie(int32_t nCookie);
	void		CopyList(CListCompat< CDownload* >& pList);
	BOOL		Link(CDownload* pDownload);
	int32_t			LinkAll();
	void		AddFilter(const CString& strFilter);
	void		RemoveFilter(const CString& strFilter);
	void		SetSchema(LPCTSTR pszURI, BOOL bRemoveOldFilters = FALSE);
	void		SetFolder(LPCTSTR pszFolder);
	void		ToXML(tinyxml2::XMLElement* pNode) const;
	bool		FromXML(const tinyxml2::XMLElement* pNode);
	BOOL		IsTemporary();
	void		SetDefaultFilters();	// Load file extensions from schema

// Inlines
public:
	inline POSITION GetIterator() const
	{
		return m_pDownloads.GetHeadPosition();
	}

	inline CDownload* GetNext(POSITION& pos) const
	{
		return m_pDownloads.GetNext( pos );
	}

	inline BOOL Contains(CDownload* pDownload) const
	{
		return m_pDownloads.Find( pDownload ) != NULL;
	}

	inline INT_PTR GetCount() const
	{
		return m_pDownloads.size();
	}
};
