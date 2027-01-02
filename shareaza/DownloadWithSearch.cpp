#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "DownloadWithSearch.h"
#include "SearchManager.h"
#include "ManagedSearch.h"
#include "QuerySearch.h"

//////////////////////////////////////////////////////////////////////
// CDownloadWithSearch construction

CDownloadWithSearch::CDownloadWithSearch()
	: m_bUpdateSearch	( true )
	, m_tSearchTime		( 0 )
	, m_tSearchCheck	( 0 )
	, m_tLastED2KGlobal	( 0 )
	, m_tLastED2KLocal	( 0 )
{
}

CDownloadWithSearch::~CDownloadWithSearch()
{
	StopSearch();
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithSearch Can Find Sources

//////////////////////////////////////////////////////////////////////
// CDownloadWithSearch find additional sources

bool CDownloadWithSearch::FindMoreSources()
{
	bool bSuccess = CDownloadWithTiger::FindMoreSources();
	
	if ( CanSearch() )
	{
		uint64_t tNow = uv_hrtime();
		if ( tNow > m_tSearchTime + (uint64_t)Settings.Downloads.SearchPeriod / 4 * 1000000ull )
		{
			m_tSearchTime = tNow;
			if ( IsSearching() ) m_pSearch->Stop();
			bSuccess = true;
		}
	}
	
	return bSuccess;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithSearch run process

void CDownloadWithSearch::RunSearch(uint64_t tNow)
{
	if ( ! CanSearch() )
	{
		StopSearch();
		return;
	}
	
	if ( tNow < m_tSearchTime + (uint64_t)Settings.Downloads.SearchPeriod * 1000000ull )
	{
		StartManualSearch();
	}
	else if ( tNow > m_tSearchCheck + 1000000ull )
	{
		bool bDataStarve = tNow > m_tReceived + (uint64_t)Settings.Downloads.StarveTimeout * 1000000ull;
		
		m_tSearchCheck = tNow;
		
		if ( bDataStarve || IsFewOnlineSources() )
		{
			StartAutomaticSearch();
		}
		else
		{
			StopSearch();
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithSearch start (or continue) a manual search

void CDownloadWithSearch::StartManualSearch()
{
	PrepareSearch();

	m_pSearch->SetPriority( CManagedSearch::spHighest );
	m_pSearch->Start();
}

bool CDownloadWithSearch::IsSearching(int32_t* pPriority) const
{
	if ( m_pSearch )
	{
		if ( pPriority )
			*pPriority = m_pSearch->GetPriority();

		return m_pSearch->IsActive();
	}
	return m_pSearch && m_pSearch->IsActive();
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithSearch start (or continue) an automatic search

void CDownloadWithSearch::StartAutomaticSearch()
{
	PrepareSearch();

	m_pSearch->SetPriority( CManagedSearch::spLowest );
	m_pSearch->Start();
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithSearch check if we can actually search

bool CDownloadWithSearch::CanSearch() const
{
	if ( IsMoving() || IsCompleted() )
		return false;

	if ( Settings.Gnutella1.EnableToday && m_oSHA1 )
		return true;
	if ( Settings.Gnutella2.EnableToday && HasHash() )
		return true;
	if (  Settings.eDonkey.EnableToday && m_oED2K )
		return true;
	if ( Settings.DC.EnableToday && m_oTiger )
		return true;

	return false;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithSearch prepare a managed search object

void CDownloadWithSearch::PrepareSearch()
{
	if ( ! m_pSearch )
		m_pSearch = new CManagedSearch();
	else if ( ! m_bUpdateSearch )
		// Search not changed
		return;
	m_bUpdateSearch = false;

	CQuerySearchPtr pSearch = m_pSearch->GetSearch();

	pSearch->m_bAndG1 = Settings.Gnutella1.EnableToday;

	if ( pSearch->m_sSearch.empty() && ! m_sName.empty() )
	{
		pSearch->m_sKeywords.clear();
		pSearch->m_sSearch = m_sName;
		pSearch->BuildWordList( false );
	}

	if ( m_oSHA1 )
	{
		pSearch->m_oSHA1 = m_oSHA1;
	}

	if ( m_oTiger )
	{
		pSearch->m_oTiger = m_oTiger;
		m_pSearch->m_bAllowDC = true;
	}
	else
	{
		m_pSearch->m_bAllowDC = false;
	}

	if ( m_oED2K )
	{
		pSearch->m_oED2K = m_oED2K;
		m_pSearch->m_bAllowED2K = true;
	}
	else
	{
		m_pSearch->m_bAllowED2K = false;
	}

	if ( m_oBTH )
	{
		pSearch->m_oBTH = m_oBTH;
	}

	if ( m_oMD5 )
	{
		pSearch->m_oMD5 = m_oMD5;
	}
	
	pSearch->m_bWantURL	= true;
	pSearch->m_bWantDN	= m_sName.empty();
	pSearch->m_bWantXML	= false;
	pSearch->m_bWantPFS	= true;
	pSearch->m_bWantCOM = false;

	if ( m_nSize == SIZE_UNKNOWN )
	{
		pSearch->m_nMinSize = 0;
		pSearch->m_nMaxSize = SIZE_UNKNOWN;
		pSearch->m_bWantDN	= true;
	}
	else
	{
		pSearch->m_nMinSize = m_nSize;
		pSearch->m_nMaxSize = m_nSize;
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithSearch stop searching

void CDownloadWithSearch::StopSearch()
{
	if ( IsSearching() )
	{
		m_pSearch->Stop();
		m_bUpdateSearch = true;
	}
}
