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
	mutable std::recursive_mutex	m_pSection;

protected:
	std::list< CDownloadGroup* > m_pList;
	CDownloadGroup*		m_pSuper;
	int32_t					m_nBaseCookie;
	int32_t					m_nSaveCookie;
	int32_t					m_nGroupCookie;

// Operations
public:
	// Get all download group target folders (unique)
	void				GetFolders(StringIList& oFolders) const;
	CDownloadGroup*		GetSuperGroup();
	CDownloadGroup*		Add(const wchar_t* pszName = nullptr, bool bTemporary = false, bool bUseExisting = false);
	void				Remove(CDownloadGroup* pGroup);
	void				Link(CDownload* pDownload);
	void				Unlink(CDownload* pDownload, bool bAndSuper = true);
	void				CreateDefault();
	std::wstring				GetCompletedPath(CDownload* pDownload) const;

	void				Clear();
	bool				Load();
	bool				Save(bool bForce = true);

protected:
	void				ToXML(tinyxml2::XMLElement* pNode);
	bool				FromXML(const tinyxml2::XMLElement* pNode);

// Inlines
public:
	const std::list< CDownloadGroup* >& GetList() const { return m_pList; }

	inline intptr_t GetCount() const
	{
		return (intptr_t)m_pList.size();
	}

	inline bool Check(CDownloadGroup* pGroup) const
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
};

extern CDownloadGroups DownloadGroups;
