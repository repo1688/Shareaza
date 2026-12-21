#pragma once

namespace tinyxml2 { class XMLElement; }


class CFilterOptions
{
public:
	CFilterOptions();

	void ToXML(tinyxml2::XMLElement* pNode) const;
	void FromXML(const tinyxml2::XMLElement* pNode);

	std::wstring m_sName; // the options set name
	std::wstring	m_sFilter;
	BOOL	m_bFilterBusy;
	BOOL	m_bFilterComments;
	BOOL	m_bFilterPartial;
	BOOL	m_bFilterPush;
	BOOL	m_bFilterUnstable;
	BOOL	m_bFilterLocal;
	BOOL	m_bFilterReject;
	BOOL	m_bFilterBogus;
	BOOL	m_bFilterDRM;
	BOOL	m_bFilterAdult;
	BOOL	m_bFilterSuspicious;
	BOOL	m_bRegExp;
	uint32_t	m_nFilterSources;
	QWORD	m_nFilterMinSize;
	QWORD	m_nFilterMaxSize;
};


class CResultFilters
{
public:
	CResultFilters();
	~CResultFilters();

	void Add(CFilterOptions *pOptions);
	void Remove(uint32_t index);
	BOOL Load();
	BOOL Save();
	void ToXML(tinyxml2::XMLElement* pNode);
	bool FromXML(const tinyxml2::XMLElement* pNode);
	int32_t Search(const std::wstring& strName) const;

	uint32_t				m_nFilters; // count of filter options
	CFilterOptions **	m_pFilters; // the array of filter options
	uint32_t				m_nDefault; // the index of the default filter options

private:
	mutable CRazaCriticalSection m_pSection;

	void Clear();
};

const uint32_t NONE = ~0u;
