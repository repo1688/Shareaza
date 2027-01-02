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
	bool	m_bFilterBusy;
	bool	m_bFilterComments;
	bool	m_bFilterPartial;
	bool	m_bFilterPush;
	bool	m_bFilterUnstable;
	bool	m_bFilterLocal;
	bool	m_bFilterReject;
	bool	m_bFilterBogus;
	bool	m_bFilterDRM;
	bool	m_bFilterSuspicious;
	bool	m_bRegExp;
	uint32_t	m_nFilterSources;
	uint64_t	m_nFilterMinSize;
	uint64_t	m_nFilterMaxSize;
};


class CResultFilters
{
public:
	CResultFilters();
	~CResultFilters();

	void Add(CFilterOptions *pOptions);
	void Remove(uint32_t index);
	bool Load();
	bool Save();
	void ToXML(tinyxml2::XMLElement* pNode);
	bool FromXML(const tinyxml2::XMLElement* pNode);
	int32_t Search(const std::wstring& strName) const;

	uint32_t				m_nFilters; // count of filter options
	CFilterOptions **	m_pFilters; // the array of filter options
	uint32_t				m_nDefault; // the index of the default filter options

private:
	mutable std::recursive_mutex m_pSection;

	void Clear();
};

const uint32_t NONE = ~0u;
