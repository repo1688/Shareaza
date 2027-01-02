#pragma once

#include "DownloadWithTiger.h"
#include "ManagedSearch.h"

class CManagedSearch;


class CDownloadWithSearch : public CDownloadWithTiger
{
public:
	bool			m_bUpdateSearch;	// Search must be updated
	uint64_t			m_tLastED2KGlobal;	// Time the last ed2k UDP GetSources was done on this download
	uint64_t			m_tLastED2KLocal;	// Time the last ed2k TCP GetSources was done on this download

	virtual bool	FindMoreSources();
	bool			IsSearching(int32_t* pPriority = nullptr) const;

protected:
	CDownloadWithSearch();
	virtual ~CDownloadWithSearch();

	void			RunSearch(uint64_t tNow);
	void			StopSearch();

private:
	CSearchPtr		m_pSearch;			// Managed search object
	uint64_t			m_tSearchTime;		// Timer for manual search
	uint64_t			m_tSearchCheck;		// Limit auto searches

	void			StartManualSearch();
	void			StartAutomaticSearch();
	bool			CanSearch() const;
	void			PrepareSearch();
};
