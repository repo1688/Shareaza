#pragma once

class CDownload;
class CDownloadGroup;

namespace tinyxml2 { class XMLElement; }


class CDownloadGroups
{
// Construction
public:
	CDownloadGroups();
	virtual ~CDownloadGroups();

// Attributes
public:
	mutable CRazaCriticalSection	m_pSection;

protected:
	CListCompat< CDownloadGroup* > m_pList;
	CDownloadGroup*		m_pSuper;
	int32_t					m_nBaseCookie;
	int32_t					m_nSaveCookie;
	int32_t					m_nGroupCookie;

// Operations
public:
	// Get all download group target folders (unique)
	void				GetFolders(StringIList& oFolders) const;
	CDownloadGroup*		GetSuperGroup();
	CDownloadGroup*		Add(const wchar_t* pszName = NULL, BOOL bTemporary = FALSE, BOOL bUseExisting = FALSE);
	void				Remove(CDownloadGroup* pGroup);
	void				Link(CDownload* pDownload);
	void				Unlink(CDownload* pDownload, BOOL bAndSuper = TRUE);
	void				CreateDefault();
	std::wstring				GetCompletedPath(CDownload* pDownload) const;

	void				Clear();
	BOOL				Load();
	BOOL				Save(BOOL bForce = TRUE);

protected:
	void				ToXML(tinyxml2::XMLElement* pNode);
	bool				FromXML(const tinyxml2::XMLElement* pNode);
	void				CleanTemporary();

// Inlines
public:
	inline POSITION GetIterator() const
	{
		if ( m_pList.empty() ) return NULL;
		auto pIt = new CListCompat<CDownloadGroup*>::const_iterator( m_pList.begin() );
		return (POSITION)pIt;
	}

	inline CDownloadGroup* GetNext(POSITION& pos) const
	{
		auto pIt = (CListCompat<CDownloadGroup*>::const_iterator*)pos;
		CDownloadGroup* p = *(*pIt);
		++(*pIt);
		if ( *pIt == m_pList.end() )
		{
			delete pIt;
			pos = NULL;
		}
		return p;
	}

	inline INT_PTR GetCount() const
	{
		return (INT_PTR)m_pList.size();
	}

	inline BOOL Check(CDownloadGroup* pGroup) const
	{
		return std::find( m_pList.begin(), m_pList.end(), pGroup ) != m_pList.end();
	}

	inline int32_t GetGroupCookie() const
	{
		return m_nGroupCookie;
	}

	inline void IncBaseCookie()
	{
		m_nBaseCookie ++;
	}

private:
	CDownloadGroups(const CDownloadGroups&);
	CDownloadGroups& operator=(const CDownloadGroups&);
};

extern CDownloadGroups DownloadGroups;
