#pragma once


class CFilterOptions
{
public:
	CFilterOptions();

	void Serialize(CArchive& ar, int32_t nVersion);

	CString m_sName; // the options set name
	CString	m_sFilter;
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
	DWORD	m_nFilterSources;
	QWORD	m_nFilterMinSize;
	QWORD	m_nFilterMaxSize;
};


class CResultFilters
{
public:
	CResultFilters();
	~CResultFilters();

	void Add(CFilterOptions *pOptions);
	void Remove(DWORD index);
	BOOL Load();
	BOOL Save();
	int32_t Search(const CString& strName) const;

	DWORD				m_nFilters; // count of filter options
	CFilterOptions **	m_pFilters; // the array of filter options
	DWORD				m_nDefault; // the index of the default filter options

private:
	mutable CRazaCriticalSection m_pSection;

	void Clear();
	void Serialize(CArchive& ar);
};

const DWORD NONE = ~0u;
