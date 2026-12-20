#pragma once

#include "DownloadWithTiger.h"
#include "ManagedSearch.h"

class CManagedSearch;


class CDownloadWithSearch : public CDownloadWithTiger
{
public:
	BOOL			m_bUpdateSearch;	// Search must be updated
	uint32_t			m_tLastED2KGlobal;	// Time the last ed2k UDP GetSources was done on this download
	uint32_t			m_tLastED2KLocal;	// Time the last ed2k TCP GetSources was done on this download

	virtual BOOL	FindMoreSources();
	BOOL			IsSearching(int32_t* pPriority = NULL) const;

protected:
	CDownloadWithSearch();
	virtual ~CDownloadWithSearch();

	BOOL			FindSourcesAllowed(uint32_t tNow) const;
	void			RunSearch(uint32_t tNow);
	void			StopSearch();

private:
	CSearchPtr		m_pSearch;			// Managed search object
	uint32_t			m_tSearchTime;		// Timer for manual search
	uint32_t			m_tSearchCheck;		// Limit auto searches

	void			StartManualSearch();
	void			StartAutomaticSearch();
	BOOL			CanSearch() const;
	void			PrepareSearch();
};
