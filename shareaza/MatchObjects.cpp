#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "MatchObjects.h"
#include "QuerySearch.h"
#include "QueryHit.h"
#include "Library.h"
#include "SharedFile.h"
#include "Schema.h"
#include "SchemaCache.h"
#include "Security.h"
#include "MetaList.h"
#include "VendorCache.h"
#include "Downloads.h"
#include "Transfers.h"
#include "XML.h"
#include "Download.h"
#include "LiveList.h"
#include "ResultFilters.h"

#define MAP_SIZE		256
#define BUFFER_GROW		64


//////////////////////////////////////////////////////////////////////
// CMatchList construction

CMatchList::CMatchList()
{
	m_pResultFilters = new CResultFilters;
	m_pResultFilters->Load();

	int32_t nDefaultFilter = m_pResultFilters->m_nDefault;

	if ( ( nDefaultFilter != NONE ) && ( (int32_t)m_pResultFilters->m_nFilters >= nDefaultFilter + 1 ) )
	{
		m_sFilter			= m_pResultFilters->m_pFilters[nDefaultFilter]->m_sFilter;
		m_bFilterBusy		= m_pResultFilters->m_pFilters[nDefaultFilter]->m_bFilterBusy;
		m_bFilterComments	= m_pResultFilters->m_pFilters[nDefaultFilter]->m_bFilterComments;
		m_bFilterPartial	= m_pResultFilters->m_pFilters[nDefaultFilter]->m_bFilterPartial;
		m_bFilterPush		= m_pResultFilters->m_pFilters[nDefaultFilter]->m_bFilterPush;
		m_bFilterUnstable	= m_pResultFilters->m_pFilters[nDefaultFilter]->m_bFilterUnstable;
		m_bFilterReject		= m_pResultFilters->m_pFilters[nDefaultFilter]->m_bFilterReject;
		m_bFilterLocal		= m_pResultFilters->m_pFilters[nDefaultFilter]->m_bFilterLocal;
		m_bFilterBogus		= m_pResultFilters->m_pFilters[nDefaultFilter]->m_bFilterBogus;
		m_bFilterDRM		= m_pResultFilters->m_pFilters[nDefaultFilter]->m_bFilterDRM;
		m_bFilterAdult		= m_pResultFilters->m_pFilters[nDefaultFilter]->m_bFilterAdult;
		m_bFilterSuspicious	= m_pResultFilters->m_pFilters[nDefaultFilter]->m_bFilterSuspicious;
		m_nFilterMinSize	= m_pResultFilters->m_pFilters[nDefaultFilter]->m_nFilterMinSize;
		m_nFilterMaxSize	= m_pResultFilters->m_pFilters[nDefaultFilter]->m_nFilterMaxSize;
		m_nFilterSources	= m_pResultFilters->m_pFilters[nDefaultFilter]->m_nFilterSources;
		m_bRegExp			= m_pResultFilters->m_pFilters[nDefaultFilter]->m_bRegExp;
	}
	else
	{
		m_bFilterBusy		= ( Settings.Search.FilterMask & ( 1 << 0 ) ) > 0;
		m_bFilterPush		= ( Settings.Search.FilterMask & ( 1 << 1 ) ) > 0;
		m_bFilterUnstable	= ( Settings.Search.FilterMask & ( 1 << 2 ) ) > 0;
		m_bFilterReject		= ( Settings.Search.FilterMask & ( 1 << 3 ) ) > 0;
		m_bFilterLocal		= ( Settings.Search.FilterMask & ( 1 << 4 ) ) > 0;
		m_bFilterBogus		= ( Settings.Search.FilterMask & ( 1 << 5 ) ) > 0;
		m_bFilterDRM		= ( Settings.Search.FilterMask & ( 1 << 6 ) ) > 0;
		m_bFilterAdult		= ( Settings.Search.FilterMask & ( 1 << 7 ) ) > 0;
		m_bFilterSuspicious	= ( Settings.Search.FilterMask & ( 1 << 8 ) ) > 0;
		m_bFilterComments	= ( Settings.Search.FilterMask & ( 1 << 10 ) ) > 0;
		m_bFilterPartial	= ( Settings.Search.FilterMask & ( 1 << 11 ) ) > 0;
		m_nFilterMinSize	= 1;
		m_nFilterMaxSize	= 0;
		m_nFilterSources	= 1;
		m_bRegExp			= FALSE;
	}

	m_nSortColumn		= -1;
	m_bSortDir			= 1;
	m_pSchema			= NULL;
	m_bNew				= FALSE;

	m_pFiles			= NULL;
	m_nFiles			= 0;

	m_nItems			= 0;
	m_nFilteredFiles	= 0;
	m_nFilteredHits		= 0;
	m_nGnutellaHits		= 0;
	m_nED2KHits			= 0;

	m_nBuffer	= 0;
	m_pSizeMap	= new CMatchFile*[ MAP_SIZE ];
	m_pMapSHA1	= new CMatchFile*[ MAP_SIZE ];
	m_pMapTiger	= new CMatchFile*[ MAP_SIZE ];
	m_pMapED2K	= new CMatchFile*[ MAP_SIZE ];
	m_pMapBTH	= new CMatchFile*[ MAP_SIZE ];
	m_pMapMD5	= new CMatchFile*[ MAP_SIZE ];
	m_pszFilter	= NULL;
	m_sRegexPattern.clear();
	m_pColumns	= NULL;
	m_nColumns	= 0;

	ClearUpdated();

	ZeroMemory( m_pSizeMap, MAP_SIZE * sizeof *m_pSizeMap );
	ZeroMemory( m_pMapSHA1, MAP_SIZE * sizeof *m_pMapSHA1 );
	ZeroMemory( m_pMapTiger, MAP_SIZE * sizeof *m_pMapTiger );
	ZeroMemory( m_pMapED2K, MAP_SIZE * sizeof *m_pMapED2K );
	ZeroMemory( m_pMapBTH, MAP_SIZE * sizeof *m_pMapBTH );
	ZeroMemory( m_pMapMD5, MAP_SIZE * sizeof *m_pMapMD5 );

	SetSortColumn( MATCH_COL_COUNT, TRUE );
}

CMatchList::~CMatchList()
{
	Clear();

	delete [] m_pColumns;
	delete [] m_pszFilter;

	delete [] m_pMapED2K;
	delete [] m_pMapTiger;
	delete [] m_pMapSHA1;
	delete [] m_pMapBTH;
	delete [] m_pMapMD5;
	delete [] m_pSizeMap;

	delete [] m_pFiles;

	delete m_pResultFilters;
}

//////////////////////////////////////////////////////////////////////
// CMatchList update stats

void CMatchList::UpdateStats()
{
	m_nItems = 0;
	m_nFilteredFiles = 0;
	m_nFilteredHits = 0;
	m_nGnutellaHits = 0;
	m_nED2KHits = 0;

	for ( uint32_t i = 0 ; i < m_nFiles ; ++i )
	{
		if ( uint32_t nItemCount = m_pFiles[ i ]->GetItemCount() )
		{
			m_nItems += nItemCount;
			m_nFilteredFiles ++;
			m_nFilteredHits += m_pFiles[ i ]->m_nFiltered;
			for ( CQueryHit* pHit = m_pFiles[ i ]->GetHits(); pHit; pHit = pHit->m_pNext )
			{
				switch ( pHit->m_nProtocol )
				{
				case PROTOCOL_G1:
				case PROTOCOL_G2:
					m_nGnutellaHits ++;
					break;
				case PROTOCOL_ED2K:
					m_nED2KHits ++;
					break;
				default:
					;
				}
			}
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CMatchList add hits

void CMatchList::AddHits(const CQueryHit* pHits, const CQuerySearch* pFilter)
{
	CRazaSingleLock pLock( &m_pSection, TRUE );
	CMatchFile** pMap = NULL;
	for ( const CQueryHit* pNext = pHits; pNext; pNext = pNext->m_pNext )
	{
		// Empty file names mean a hit for the currently downloading file.
		// We just clicked the search result while the search was in progress.
		// The size may be zero or match the size of the file.
		// Empty file names are caught by the next clause and deleted.

		if ( Security.IsDenied( &pNext->m_pAddress ) ||
			Security.IsDenied( pNext ) ||
			pNext->m_sName.empty() ||		// Empty name
			pNext->m_nSize == 0 ||			// size is 0
			pNext->m_nSize == SIZE_UNKNOWN )// size is SIZE_UNKNOWN (0xFFFFFFFFFFFFFFFF). NOTE because of Gnutella without GGEP
											// "LF" extension can only handle up to 4GB-1B size(can be 2GB-1 depending on sign
											// handling of the value), large files can have SIZE_UNKNOWN value if no GGEP "LF"
											// was on QueryHit packet. but because of current implementation of list (always
											// added to filesize maps without check) these hit has to be rejected.
		{
			// Skip bad hit
			continue;
		}

		CQueryHit* pHit = new CQueryHit( *pNext );
		if ( ! pHit )
			// Out of memory
			break;

		pHit->m_bNew = m_bNew;

		if ( pFilter )
		{
			// TODO: pHit->m_bExactMatch is broken anyway, since it m_sKeywords
			// has no punctuation marks.
			// Consider this:
			//
			// pHit->m_sKeywords = pHit->m_sName;
			// pFilter->MakeKeywords( pHit->m_sKeywords, false );
			//
			// Then we can tokenize strings to word lists by using space
			// as a separator, sort 2 lists and compare.
			//
			// Spammers abuse hits using such technique:
			// "Your keywords (bla-blah)" and also "Your keywords [bla-blah]"
			//
			// Thus, we can filter them if we get two or more the same keyword
			// lists from one user.

			if ( _tcsistr( pFilter->m_sKeywords.c_str(), pHit->m_sName.c_str() ) == 0 )
				pHit->m_bExactMatch = TRUE;

			pHit->m_bMatched = pFilter->Match( pHit->m_sName.c_str(),
				( pHit->m_pSchema ? pHit->m_pSchema->GetURI().c_str() : NULL ), pHit->m_pXML, pHit );

			// ToDo: Change to pHit->m_bMatched when we will be able to get folder name
			// from hits. Raza sends hits if folder name matches the search keywords too.
			// For now, just move such files to bogus.
			if ( Settings.Search.SchemaTypes && pFilter->m_pSchema )
			{
				if ( !pHit->m_bMatched && pFilter->m_pSchema->Equals( pHit->m_pSchema ) )
				{
					pHit->m_bBogus = TRUE;
				}
				else
				{
					pHit->m_bBogus = ! pFilter->m_pSchema->FilterType( pHit->m_sName.c_str() );
				}
			}
		}
		else
		{
			pHit->m_bMatched = TRUE;
		}

		FilterHit( pHit );

		CMatchFile* pFile	= NULL;
		FILESTATS Stats = {};

		if ( pHit->m_oSHA1 )
		{
			pFile = FindFileAndAddHit( pHit, fSHA1, &Stats );
		}
		if ( pFile == NULL && pHit->m_oTiger )
		{
			pFile = FindFileAndAddHit( pHit, fTiger, &Stats );
		}
		if ( pFile == NULL && pHit->m_oED2K )
		{
			pFile = FindFileAndAddHit( pHit, fED2K, &Stats );
		}
		if ( pFile == NULL && pHit->m_oBTH )
		{
			pFile = FindFileAndAddHit( pHit, fBTH, &Stats );
		}
		if ( pFile == NULL && pHit->m_oMD5 )
		{
			pFile = FindFileAndAddHit( pHit, fMD5, &Stats );
		}

		if ( pFile == NULL
			&& ( ( ! pHit->m_oSHA1 && ! pHit->m_oTiger && ! pHit->m_oED2K && ! pHit->m_oBTH && ! pHit->m_oMD5 )
				|| !Settings.General.HashIntegrity ) )
		{
			pFile = FindFileAndAddHit( pHit, fSize, &Stats );
		}

		if ( pFile )
		{
			// New hit for the existing file
			pMap = m_pFiles;
			for ( uint32_t nCount = m_nFiles ; nCount ; nCount--, pMap++ )
			{
				if ( *pMap == pFile )
				{
					if ( m_nSortColumn >= 0 )
					{
						UpdateRange( m_nFiles - nCount );
						MoveMemory( pMap, pMap + 1, ( nCount - 1 ) * sizeof *pMap );
						m_nFiles--;
						InsertSorted( pFile );
					}
					else
					{
						UpdateRange( m_nFiles - nCount, m_nFiles - nCount );
					}
					break;
				}
			}
		}
		else
		{
			// New file hit
			pFile = new CMatchFile( this, pHit );
			if ( ! pFile )
			{
				// Out of memory
				delete pHit;
				break;
			}

			pFile->m_bNew = m_bNew;

			if ( m_nFiles + 1 > m_nBuffer )
			{
				if ( CMatchFile** pFiles = new CMatchFile*[ m_nBuffer + BUFFER_GROW ] )
				{
					if ( m_pFiles )
					{
						CopyMemory( pFiles, m_pFiles, m_nFiles * sizeof( CMatchFile* ) );
						delete [] m_pFiles;
					}
					m_nBuffer += BUFFER_GROW;
					m_pFiles = pFiles;
				}
				else
				{
					// Out of memory
					delete pFile;
					break;
				}
			}

			pMap = m_pSizeMap + (uint32_t)( pFile->m_nSize & 0xFF );
			pFile->m_pNextSize = *pMap;
			*pMap = pFile;

			if ( m_nSortColumn >= 0 )
			{
				InsertSorted( pFile );
			}
			else
			{
				UpdateRange( m_nFiles );
				m_pFiles[ m_nFiles++ ] = pFile;
			}
		}

		if ( ! Stats.bHadSHA1 && pFile->m_oSHA1 )
		{
			pMap = m_pMapSHA1 + pFile->m_oSHA1[ 0 ];
			pFile->m_pNextSHA1 = *pMap;
			*pMap = pFile;
		}
		if ( ! Stats.bHadTiger && pFile->m_oTiger )
		{
			pMap = m_pMapTiger + pFile->m_oTiger[ 0 ];
			pFile->m_pNextTiger = *pMap;
			*pMap = pFile;
		}
		if ( ! Stats.bHadED2K && pFile->m_oED2K )
		{
			pMap = m_pMapED2K + pFile->m_oED2K[ 0 ];
			pFile->m_pNextED2K = *pMap;
			*pMap = pFile;
		}
		if ( ! Stats.bHadBTH && pFile->m_oBTH )
		{
			pMap = m_pMapBTH + pFile->m_oBTH[ 0 ];
			pFile->m_pNextBTH = *pMap;
			*pMap = pFile;
		}
		if ( ! Stats.bHadMD5 && pFile->m_oMD5 )
		{
			pMap = m_pMapMD5 + pFile->m_oMD5[ 0 ];
			pFile->m_pNextMD5 = *pMap;
			*pMap = pFile;
		}
	}

	UpdateStats();
}

CMatchFile* CMatchList::FindFileAndAddHit(CQueryHit* pHit, const findType nFindFlag, FILESTATS* Stats)
{
	CMatchFile** pMap;

	switch( nFindFlag )
	{
	case fSHA1:
		pMap = m_pMapSHA1 + pHit->m_oSHA1[ 0 ];
		break;
	case fTiger:
		pMap = m_pMapTiger + pHit->m_oTiger[ 0 ];
		break;
	case fED2K:
		pMap = m_pMapED2K + pHit->m_oED2K[ 0 ];
		break;
	case fBTH:
		pMap = m_pMapBTH + pHit->m_oBTH[ 0 ];
		break;
	case fMD5:
		pMap = m_pMapMD5 + pHit->m_oMD5[ 0 ];
		break;
	case fSize:
		pMap = m_pSizeMap + (uint32_t)( pHit->m_nSize & 0xFF );
		break;
	default:
		return NULL;
	}

	for ( CMatchFile* pSeek = *pMap ; pSeek ; )
	{
		bool bValid = false;

		switch( nFindFlag )
		{
		case fSHA1:
			bValid = validAndEqual( pSeek->m_oSHA1, pHit->m_oSHA1 );
			break;
		case fTiger:
			bValid = validAndEqual( pSeek->m_oTiger, pHit->m_oTiger );
			break;
		case fED2K:
			bValid = validAndEqual( pSeek->m_oED2K, pHit->m_oED2K );
			break;
		case fBTH:
			bValid = validAndEqual( pSeek->m_oBTH, pHit->m_oBTH );
			break;
		case fMD5:
			bValid = validAndEqual( pSeek->m_oMD5, pHit->m_oMD5 );
			break;
		case fSize:
			bValid = pSeek->m_nSize && pHit->m_bSize && ( pSeek->m_nSize == pHit->m_nSize );
			break;
		}

		if ( bValid )
		{
			bool bHadSHA1 = pSeek->m_oSHA1;
			bool bHadTiger = pSeek->m_oTiger;
			bool bHadED2K = pSeek->m_oED2K;
			bool bHadBTH = pSeek->m_oBTH;
			bool bHadMD5 = pSeek->m_oMD5;

			if ( pSeek->Add( pHit, ( nFindFlag != fSize ) ) )
			{
				Stats->bHadSHA1	 |= bHadSHA1;
				Stats->bHadTiger |= bHadTiger;
				Stats->bHadED2K	 |= bHadED2K;
				Stats->bHadBTH	 |= bHadBTH;
				Stats->bHadMD5	 |= bHadMD5;

				return pSeek;
			}
			//else
				// TODO: Equal hashes for different files or bad hit
		}

		if ( nFindFlag == fSize )
		{
			Stats->bHadSHA1 = false;
			Stats->bHadTiger = false;
			Stats->bHadED2K = false;
			Stats->bHadBTH = false;
			Stats->bHadMD5 = false;
		}

		switch( nFindFlag )
		{
		case fSHA1:
			pSeek = pSeek->m_pNextSHA1;
			break;
		case fTiger:
			pSeek = pSeek->m_pNextTiger;
			break;
		case fED2K:
			pSeek = pSeek->m_pNextED2K;
			break;
		case fBTH:
			pSeek = pSeek->m_pNextBTH;
			break;
		case fMD5:
			pSeek = pSeek->m_pNextMD5;
			break;
		case fSize:
			pSeek = pSeek->m_pNextSize;
			break;
		}
	}

	return NULL;
}

//////////////////////////////////////////////////////////////////////
// CMatchList insert to a sorted array

void CMatchList::InsertSorted(CMatchFile* pFile)
{
	int32_t nFirst = 0;
	for ( int32_t nLast = m_nFiles - 1 ; nLast >= nFirst ; )
	{
		uint32_t nMiddle = ( nFirst + nLast ) >> 1;

		if ( pFile->Compare( m_pFiles[ nMiddle ] ) == m_bSortDir )
		{
			nFirst = nMiddle + 1;
		}
		else
		{
			nLast = nMiddle - 1;
		}
	}

	MoveMemory( m_pFiles + nFirst + 1, m_pFiles + nFirst, ( m_nFiles - nFirst ) * sizeof *m_pFiles );
	m_pFiles[ nFirst ] = pFile;
	m_nFiles++;
	UpdateRange( nFirst );
}

//////////////////////////////////////////////////////////////////////
// CMatchList searching

uint32_t CMatchList::FileToItem(CMatchFile* pFile)
{
	CRazaSingleLock pLock( &m_pSection, TRUE );

	CMatchFile** pLoop = m_pFiles;

	for ( uint32_t nCount = 0 ; nCount < m_nFiles ; nCount++, pLoop++ )
	{
		if ( *pLoop == pFile ) return nCount;
	}

	return 0xFFFFFFFF;
}

//////////////////////////////////////////////////////////////////////
// CMatchList clear

void CMatchList::Clear()
{
	CRazaSingleLock pLock( &m_pSection, TRUE );

	m_pSelectedFiles.clear();
	m_pSelectedHits.clear();

	ZeroMemory( m_pSizeMap, MAP_SIZE * sizeof *m_pSizeMap );
	ZeroMemory( m_pMapSHA1, MAP_SIZE * sizeof *m_pMapSHA1 );
	ZeroMemory( m_pMapTiger, MAP_SIZE * sizeof *m_pMapTiger );
	ZeroMemory( m_pMapED2K, MAP_SIZE * sizeof *m_pMapED2K );
	ZeroMemory( m_pMapBTH, MAP_SIZE * sizeof *m_pMapBTH );
	ZeroMemory( m_pMapMD5, MAP_SIZE * sizeof *m_pMapMD5 );

	if ( m_pFiles )
	{
		CMatchFile** pLoop = m_pFiles;

		for ( uint32_t nCount = m_nFiles ; nCount ; nCount--, pLoop++ )
		{
			if ( *pLoop ) delete (*pLoop);
		}
	}

	m_nFiles			= 0;

	UpdateStats();
	UpdateRange();
}

//////////////////////////////////////////////////////////////////////
// CMatchList selection

BOOL CMatchList::Select(CMatchFile* pFile, CQueryHit* pHit, BOOL bSelected)
{
	if ( pHit != NULL )
	{
		if ( pHit->m_bSelected == bSelected ) return FALSE;
		pHit->m_bSelected = bSelected;

		if ( bSelected )
			m_pSelectedHits.push_back( pHit );
		else
		{
			auto it = std::find( m_pSelectedHits.begin(), m_pSelectedHits.end(), pHit );
			if ( it != m_pSelectedHits.end() ) m_pSelectedHits.erase( it );
		}
	}
	else if ( pFile != NULL )
	{
		if ( pFile->m_bSelected == bSelected ) return FALSE;
		pFile->m_bSelected = bSelected;

		if ( bSelected )
			m_pSelectedFiles.push_back( pFile );
		else
		{
			auto it = std::find( m_pSelectedFiles.begin(), m_pSelectedFiles.end(), pFile );
			if ( it != m_pSelectedFiles.end() ) m_pSelectedFiles.erase( it );
		}
	}

	if ( pFile != NULL )
	{
		uint32_t nIndex = FileToItem( pFile );
		UpdateRange( nIndex, nIndex );
	}

	return TRUE;
}

CMatchFile* CMatchList::GetSelectedFile(BOOL bFromHit) const
{
	if ( m_pSelectedFiles.size() != 1 )
	{
		if ( bFromHit == FALSE ) return NULL;

		CQueryHit* pHit = GetSelectedHit();
		if ( pHit == NULL ) return NULL;

		CMatchFile** pLoop = m_pFiles;

		for ( uint32_t nCount = m_nFiles ; nCount ; nCount--, pLoop++ )
		{
			if ( (*pLoop)->Check( pHit ) ) return *pLoop;
		}

		return NULL;
	}

	return m_pSelectedFiles.GetHead();
}

CQueryHit* CMatchList::GetSelectedHit() const
{
	if ( m_pSelectedHits.size() != 1 )
	{
		if ( m_pSelectedFiles.size() != 1 ) return NULL;
		CMatchFile* pFile = m_pSelectedFiles.GetHead();
		return ( pFile->m_nFiltered == 1 ) ? pFile->GetHits() : NULL;
	}

	return m_pSelectedHits.GetHead();
}

INT_PTR CMatchList::GetSelectedCount() const
{
	return m_pSelectedFiles.size() + m_pSelectedHits.size();
}

BOOL CMatchList::ClearSelection()
{
	CRazaSingleLock pLock( &m_pSection, TRUE );

	CMatchFile** pLoop = m_pFiles;
	BOOL bChanged = FALSE;

	for ( uint32_t nCount = 0 ; nCount < m_nFiles ; nCount++, pLoop++ )
	{
		bChanged = (*pLoop)->ClearSelection();
		if ( bChanged )
		{
			UpdateRange( nCount, nCount );
		}
	}

	m_pSelectedFiles.clear();
	m_pSelectedHits.clear();

	return bChanged;
}

std::wstring CMatchList::CreateRegExpFilter(const std::wstring& strPattern)
{
	m_sRegexPattern = strPattern;
	return m_sRegexPattern;
}

//////////////////////////////////////////////////////////////////////
// CMatchList filter

void CMatchList::Filter()
{
	CRazaSingleLock pLock( &m_pSection, TRUE );

	Settings.Search.FilterMask = 0;

	if ( m_bFilterBusy )		Settings.Search.FilterMask |= ( 1 << 0 );
	if ( m_bFilterPush )		Settings.Search.FilterMask |= ( 1 << 1 );
	if ( m_bFilterUnstable )	Settings.Search.FilterMask |= ( 1 << 2 );
	if ( m_bFilterReject )		Settings.Search.FilterMask |= ( 1 << 3 );
	if ( m_bFilterLocal )		Settings.Search.FilterMask |= ( 1 << 4 );
	if ( m_bFilterBogus	)		Settings.Search.FilterMask |= ( 1 << 5 );
	if ( m_bFilterDRM )			Settings.Search.FilterMask |= ( 1 << 6 );
	if ( m_bFilterAdult	)		Settings.Search.FilterMask |= ( 1 << 7 );
	if ( m_bFilterSuspicious )	Settings.Search.FilterMask |= ( 1 << 8 );
	if ( m_bRegExp )			Settings.Search.FilterMask |= ( 1 << 9 );
	if ( m_bFilterComments )	Settings.Search.FilterMask |= ( 1 << 10 );
	if ( m_bFilterPartial )		Settings.Search.FilterMask |= ( 1 << 11 );

	delete [] m_pszFilter;
	m_pszFilter = NULL;

	if ( m_sFilter.length() )
	{
		if ( m_bRegExp )
		{
			m_sFilter = CreateRegExpFilter( m_sFilter );
		}
		else
		{
			int32_t nWordLen = 3;
			const wchar_t* pszPtr = m_sFilter.c_str();
			BOOL bQuote = FALSE;
			BOOL bNot = FALSE;

			CListCompat< std::wstring > pWords;

			int32_t nStart = 0, nPos = 0;
			for ( ; *pszPtr ; nPos++, pszPtr++ )
			{
				if ( *pszPtr == '\"' || ( ! bQuote && ( *pszPtr == ' ' || *pszPtr == '\t' || *pszPtr == '-' ) ) )
				{
					if ( nStart < nPos )
					{
						pWords.push_back( std::wstring( 1, ( bNot ? L'-' : L'+' ) ) + m_sFilter.substr( (std::min)( size_t(  nStart ), m_sFilter.size() ),  nPos - nStart  ) );
						nWordLen += ( nPos - nStart ) + 2;
					}

					nStart = nPos + 1;

					if ( *pszPtr == '\"' )
					{
						bQuote = ! bQuote;
					}
					else if ( *pszPtr == '-' && ! bQuote )
					{
						bNot = TRUE;
					}

					if ( bNot && ! bQuote && *pszPtr != '-' ) bNot = FALSE;
				}
			}

			if ( nStart < nPos )
			{
				pWords.push_back( std::wstring( 1, ( bNot ? L'-' : L'+' ) ) + m_sFilter.substr( (std::min)( size_t(  nStart ), m_sFilter.size() ),  nPos - nStart  ) );
				nWordLen += ( nPos - nStart ) + 2;
			}

			m_pszFilter = new wchar_t[ nWordLen ];
			wchar_t* pszFilter = m_pszFilter;

			for ( POSITION pos = pWords.GetHeadPosition() ; pos ; )
			{
				std::wstring strWord = pWords.GetNext( pos );
				CopyMemory( pszFilter, strWord.c_str(), sizeof(wchar_t) * ( strWord.length() + 1 ) );
				pszFilter += strWord.length() + 1;
			}

			*pszFilter++ = 0;
			*pszFilter++ = 0;
		}
	}

	for ( uint32_t i = 0 ; i < m_nFiles ; ++i )
	{
		if ( ! m_pFiles[ i ]->Filter() )
		{
			if ( m_pFiles[ i ]->m_bSelected )
				Select( m_pFiles[ i ], NULL, FALSE );
		}
	}

	UpdateStats();

	SetSortColumn( m_nSortColumn, m_bSortDir < 0 );
	UpdateRange();
}

//////////////////////////////////////////////////////////////////////
// CMatchList hit filtering

BOOL CMatchList::FilterHit(CQueryHit* pHit)
{
	pHit->m_bFiltered = FALSE;
	const wchar_t* pszName = pHit->m_sName.c_str();

	if ( pHit->m_nSpeed )
		pHit->m_sSpeed = Settings.SmartSpeed( pHit->m_nSpeed, KiloBytes );
	else
		pHit->m_sSpeed.clear();

	if ( m_bRegExp && ! m_sRegexPattern.empty() )
	{
		if ( ! RegExp::Match( m_sRegexPattern.c_str(), pHit->m_sName.c_str() ) )
			return FALSE;
	}

	if ( ( m_bFilterBusy && pHit->m_bBusy == TRI_TRUE ) ||
	//	( m_bFilterPush && pHit->m_bPush == TRI_TRUE && pHit->m_nProtocol != PROTOCOL_ED2K ) ||
		( m_bFilterPush && pHit->m_bPush == TRI_TRUE ) ||
		( m_bFilterUnstable && pHit->m_bStable == TRI_FALSE ) ||
		( m_bFilterReject && pHit->m_bMatched == FALSE ) ||
		( m_bFilterBogus && pHit->m_bBogus ) ||
		( m_nFilterMinSize > 0 && pHit->m_nSize < m_nFilterMinSize ) ||
		( m_nFilterMaxSize > 0 && pHit->m_nSize > m_nFilterMaxSize ) ||
		( m_bFilterComments && !pHit->m_sComments.empty() ) ||
		( m_bFilterPartial && pHit->m_nPartial > 0))
		return FALSE;

	if ( m_pszFilter )
	{
		for ( const wchar_t* pszFilter = m_pszFilter ; *pszFilter ; )
		{
			if ( *pszFilter == '-' )
			{
				if ( _tcsistr( pszName, pszFilter + 1 ) != NULL ) return FALSE;
			}
			else
			{
				if ( _tcsistr( pszName, pszFilter + 1 ) == NULL ) return FALSE;
			}

			pszFilter += _tcslen( pszFilter + 1 ) + 2;
		}
	}

	// Global adult filter and Local adult filter
	if ( Settings.Search.AdultFilter || m_bFilterAdult )
	{
		if ( AdultFilter.IsHitAdult( pszName ) )
			return FALSE;
	}

	return ( pHit->m_bFiltered = TRUE );
}

//////////////////////////////////////////////////////////////////////
// CMatchList schema selection

void CMatchList::SelectSchema(CSchemaPtr pSchema, CSchemaMemberList* pColumns)
{
	CRazaSingleLock pLock( &m_pSection, TRUE );

	CMatchFile** pLoop = m_pFiles;

	for ( uint32_t nCount = m_nFiles ; nCount ; nCount--, pLoop++ )
	{
		if ( (*pLoop)->m_pColumns )
		{
			delete [] (*pLoop)->m_pColumns;
			(*pLoop)->m_pColumns = NULL;
			(*pLoop)->m_nColumns = 0;
		}
	}

	delete [] m_pColumns;
	m_pColumns	= NULL;
	m_nColumns	= 0;
	m_pSchema	= pSchema;

	if ( ! pSchema || ! pColumns ) return;

	m_pColumns = new CSchemaMemberPtr[ pColumns->GetCount() ];

	for ( POSITION pos = pColumns->GetHeadPosition() ; pos ; )
	{
		m_pColumns[ m_nColumns++ ] = pColumns->GetNext( pos );
	}

	Filter();
}

//////////////////////////////////////////////////////////////////////
// CMatchList sort column selection

void CMatchList::SetSortColumn(int32_t nColumn, BOOL bDirection)
{
	m_nSortColumn	= nColumn;
	m_bSortDir		= bDirection ? -1 : 1;

	if ( m_nSortColumn < 0 || ! m_nFiles ) return;

	int32_t nFirst		= 0;
	int32_t nLast		= m_nFiles - 1;
	uint32_t nStack	= 0;

	int32_t nStackFirst[128];
	int32_t nStackLast[128];

	for ( ; ; )
	{
		if ( nLast - nFirst <= 16 )
		{
			int32_t nIndex;
			CMatchFile* pPrevious = m_pFiles[ nFirst ];
			CMatchFile* pCurrent;

			for ( nIndex = nFirst + 1 ; nIndex <= nLast ; ++nIndex )
			{
				pCurrent = m_pFiles[ nIndex ];

				if ( pPrevious->Compare( pCurrent ) == m_bSortDir )
				{
					int32_t nIndex2;
					m_pFiles[ nIndex ] = pPrevious;

					for ( nIndex2 = nIndex - 1 ; nIndex2 > nFirst ; )
					{
						CMatchFile* pTemp = m_pFiles[ nIndex2 - 1 ];

						if ( pTemp->Compare( pCurrent ) == m_bSortDir )
						{
							m_pFiles[ nIndex2-- ] = pTemp;
						}
						else break;
					}
					m_pFiles[ nIndex2 ] = pCurrent;
				}
				else
				{
					pPrevious = pCurrent;
				}
			}
		}
		else
		{
			CMatchFile* pPivot;
			{
				CMatchFile* pTemp;
				uint32_t nMiddle = ( nFirst + nLast ) >> 1;

				pTemp = m_pFiles[ nFirst ];
				if ( pTemp->Compare( m_pFiles[ nLast ] ) == m_bSortDir )
				{
					m_pFiles[ nFirst ] = m_pFiles[ nLast ]; m_pFiles[ nLast ] = pTemp;
				}

				pTemp = m_pFiles[ nMiddle ];
				if ( m_pFiles[ nFirst ]->Compare( pTemp ) == m_bSortDir )
				{
					m_pFiles[ nMiddle ] = m_pFiles[ nFirst ]; m_pFiles[ nFirst ] = pTemp;
				}

				pTemp = m_pFiles[ nLast ];
				if ( m_pFiles[ nMiddle ]->Compare( pTemp ) == m_bSortDir )
				{
					m_pFiles[ nLast ] = m_pFiles[ nMiddle ]; m_pFiles[ nMiddle ] = pTemp;
				}
				pPivot = m_pFiles[ nMiddle ];
			}
			{
				uint32_t nUp;
				{
					uint32_t nDown = nFirst;
					nUp = nLast;

					for ( ; ; )
					{
						do
						{
							++nDown;
						} while ( pPivot->Compare( m_pFiles[ nDown ] ) == m_bSortDir );
						do
						{
							--nUp;
						} while ( m_pFiles[ nUp ]->Compare( pPivot ) == m_bSortDir );

						if ( nUp > nDown )
						{
							CMatchFile* pTemp = m_pFiles[ nDown ];
							m_pFiles[ nDown ] = m_pFiles[ nUp ];
							m_pFiles[ nUp ] = pTemp;
						}
						else
							break;
					}
				}
				{
					if ( ( nUp - nFirst + 1 ) >= ( nLast - nUp ) )
					{
						nStackFirst[ nStack ]	= nFirst;
						nStackLast[ nStack++ ]	= nUp;

						nFirst = nUp + 1;
					}
					else
					{
						nStackFirst[ nStack ]	= nUp + 1;
						nStackLast[ nStack++ ]	= nLast;

						nLast = nUp;
					}
				}
				continue;
			}
		}

		if ( nStack > 0 )
		{
			nFirst = nStackFirst[ --nStack ];
			nLast = nStackLast[ nStack ];
		}
		else
			break;
	}

	UpdateRange();
}

//////////////////////////////////////////////////////////////////////
// CMatchList updates

void CMatchList::UpdateRange(uint32_t nMin, uint32_t nMax)
{
	m_nUpdateMin = min( m_nUpdateMin, nMin );
	m_nUpdateMax = max( m_nUpdateMax, nMax );
	m_bUpdated = TRUE;
}

void CMatchList::ClearUpdated()
{
	m_bUpdated		= FALSE;
	m_nUpdateMin	= 0xFFFFFFFF;
	m_nUpdateMax	= 0;
}

//////////////////////////////////////////////////////////////////////
// CMatchList clear new

void CMatchList::ClearNew()
{
	CRazaSingleLock pLock( &m_pSection, TRUE );

	for ( uint32_t nFile = 0 ; nFile < m_nFiles ; nFile++ )
	{
		if ( m_pFiles[ nFile ] ) m_pFiles[ nFile ]->ClearNew();
	}

	m_bNew = TRUE;
}

//////////////////////////////////////////////////////////////////////
// CMatchList serialize


void CMatchList::SanityCheck()
{
	for ( uint32_t nFile = 0 ; nFile < m_nFiles ; )
	{
		CMatchFile* pFile = m_pFiles[ nFile ];

		pFile->SanityCheck();

		// If file lost all of its hits then delete it
		if ( pFile->GetTotalHitsCount() == 0 )
		{
			// Remove file from Files array
			m_nFiles--;
			if ( nFile < m_nFiles )
			{
				MoveMemory( m_pFiles + nFile, m_pFiles + nFile + 1,
					( m_nFiles - nFile ) * sizeof *m_pFiles );
				UpdateRange( nFile );
			}
			else
				m_pFiles[ nFile ] = NULL;

			delete pFile;
		}
		else
			nFile++;
	}
}

//////////////////////////////////////////////////////////////////////
// CMatchFile construction

CMatchFile::CMatchFile(CMatchList* pList, CQueryHit* pHit) :
	m_pList			( pList ),
	m_pHits			( NULL ),
	m_pBest			( NULL ),
	m_nTotal		( 0 ),
	m_nFiltered		( 0 ),
	m_nSources		( 0 ),
	m_pNextSize		( NULL ),
	m_pNextSHA1		( NULL ),
	m_pNextTiger	( NULL ),
	m_pNextED2K		( NULL ),
	m_pNextBTH		( NULL ),
	m_pNextMD5		( NULL ),
	m_bBusy			( TRI_UNKNOWN ),
	m_bPush			( TRI_UNKNOWN ),
	m_bStable		( TRI_UNKNOWN ),
	m_nSpeed		( 0 ),
	m_nRating		( 0 ),
	m_nRated		( 0 ),
	m_bDRM			( FALSE ),
	m_bSuspicious	( FALSE ),
	m_bCollection	( FALSE ),
	m_bTorrent		( FALSE ),
	m_bExpanded		( Settings.Search.ExpandMatches ),
	m_bSelected		( FALSE ),
	m_bExisting		( TRI_UNKNOWN ),
	m_bDownload		( FALSE ),
	m_bNew			( FALSE ),
	m_bOneValid		( FALSE ),
	m_pColumns		( NULL ),
	m_nColumns		( 0 ),
	m_pTime			( CTime::GetCurrentTime() )
{
	// TODO: Change to SIZE_UNKNOWN without the size
	m_nSize			= ( pHit && pHit->m_bSize ) ? pHit->m_nSize : 0;
	m_sSize			= Settings.SmartVolume( m_nSize );

	if ( pHit ) Add( pHit );
}

CMatchFile::~CMatchFile()
{
	// Remove file form Size Map
	if ( m_pList && m_pList->m_pSizeMap )
	{
		CMatchFile** pMap = m_pList->m_pSizeMap + (uint32_t)( m_nSize & 0xFF );
		CMatchFile* pPrevFile = NULL;
		for ( CMatchFile* pFile = *pMap; pFile; pFile = pFile->m_pNextSize )
		{
			if ( this == pFile )
			{
				if ( pPrevFile )
					pPrevFile->m_pNextSize = m_pNextSize;
				else
					*pMap = m_pNextSize;
				break;
			}
			pPrevFile = pFile;
		}
	}

	// Remove file form SHA1 Map
	if ( m_oSHA1 && m_pList && m_pList->m_pMapSHA1 )
	{
		CMatchFile** pMap = m_pList->m_pMapSHA1 + m_oSHA1[ 0 ];
		CMatchFile* pPrevFile = NULL;
		for ( CMatchFile* pFile = *pMap; pFile; pFile = pFile->m_pNextSHA1 )
		{
			if ( this == pFile )
			{
				if ( pPrevFile )
					pPrevFile->m_pNextSHA1 = m_pNextSHA1;
				else
					*pMap = m_pNextSHA1;
				break;
			}
			pPrevFile = pFile;
		}
	}

	// Remove file form Tiger Map
	if ( m_oTiger && m_pList && m_pList->m_pMapTiger )
	{
		CMatchFile** pMap = m_pList->m_pMapTiger + m_oTiger[ 0 ];
		CMatchFile* pPrevFile = NULL;
		for ( CMatchFile* pFile = *pMap; pFile; pFile = pFile->m_pNextTiger )
		{
			if ( this == pFile )
			{
				if ( pPrevFile )
					pPrevFile->m_pNextTiger = m_pNextTiger;
				else
					*pMap = m_pNextTiger;
				break;
			}
			pPrevFile = pFile;
		}
	}

	// Remove file form ED2K Map
	if ( m_oED2K && m_pList && m_pList->m_pMapED2K )
	{
		CMatchFile** pMap = m_pList->m_pMapED2K + m_oED2K[ 0 ];
		CMatchFile* pPrevFile = NULL;
		for ( CMatchFile* pFile = *pMap; pFile; pFile = pFile->m_pNextED2K )
		{
			if ( this == pFile )
			{
				if ( pPrevFile )
					pPrevFile->m_pNextED2K = m_pNextED2K;
				else
					*pMap = m_pNextED2K;
				break;
			}
			pPrevFile = pFile;
		}
	}

	// Remove file form BTH Map
	if ( m_oBTH && m_pList && m_pList->m_pMapBTH )
	{
		CMatchFile** pMap = m_pList->m_pMapBTH + m_oBTH[ 0 ];
		CMatchFile* pPrevFile = NULL;
		for ( CMatchFile* pFile = *pMap; pFile; pFile = pFile->m_pNextBTH )
		{
			if ( this == pFile )
			{
				if ( pPrevFile )
					pPrevFile->m_pNextBTH = m_pNextBTH;
				else
					*pMap = m_pNextBTH;
				break;
			}
			pPrevFile = pFile;
		}
	}

	// Remove file form MD5 Map
	if ( m_oMD5 && m_pList && m_pList->m_pMapMD5 )
	{
		CMatchFile** pMap = m_pList->m_pMapMD5 + m_oMD5[ 0 ];
		CMatchFile* pPrevFile = NULL;
		for ( CMatchFile* pFile = *pMap; pFile; pFile = pFile->m_pNextMD5 )
		{
			if ( this == pFile )
			{
				if ( pPrevFile )
					pPrevFile->m_pNextMD5 = m_pNextMD5;
				else
					*pMap = m_pNextMD5;
				break;
			}
			pPrevFile = pFile;
		}
	}

	// Remove all Hits
	if ( m_pHits )
	{
		for ( CQueryHit* pHit = m_pHits ; pHit ; )
		{
			CQueryHit* pNext = pHit->m_pNext;

			// Remove hit from selected hits
			if ( m_pList )
			{
				auto it = std::find( m_pList->m_pSelectedHits.begin(), m_pList->m_pSelectedHits.end(), pHit );
				if ( it != m_pList->m_pSelectedHits.end() ) m_pList->m_pSelectedHits.erase( it );
			}

			delete pHit;
			pHit = pNext;
		}
	}

	// Remove from selected files
	if ( m_pList )
		{
			auto it = std::find( m_pList->m_pSelectedFiles.begin(), m_pList->m_pSelectedFiles.end(), this );
			if ( it != m_pList->m_pSelectedFiles.end() ) m_pList->m_pSelectedFiles.erase( it );
		}

	delete [] m_pColumns;
}

void CMatchFile::RefreshStatus()
{
#ifdef _DEBUG
	uint32_t nTotal = 0;
#endif // _DEBUG

	m_nRating = 0;
	m_nRated = 0;
	m_nFiltered = 0;
	m_nSources = 0;
	m_nSpeed = 0;
	m_sSpeed.clear();

	// Phase 3: CMap<CString,DWORD> → std::map（CString 有 operator<）
	std::map< std::wstring, uint32_t > oNameRatings;
	// InitHashTable 注释掉 — std::map 是有序树
	// oNameRatings.reserve( GetBestHashTableSize( m_nTotal ) );

	uint32_t nBestVote = 0;
	for ( CQueryHit* pHit = m_pHits ; pHit ; pHit = pHit->m_pNext )
	{
		if ( pHit->m_nRating )
		{
			m_nRating += pHit->m_nRating;
			m_nRated ++;
		}
		if ( pHit->m_bFiltered )
		{
			m_nFiltered ++;
		}
		m_nSources = max( m_nSources, pHit->GetSources() );
		m_nSpeed += pHit->m_nSpeed;

		// Phase 3: CMap Lookup → find/end
		uint32_t nVote = 0;
		auto itN = oNameRatings.find( pHit->m_sName );
		if ( itN != oNameRatings.end() ) nVote = itN->second;
		oNameRatings [pHit->m_sName] = ++nVote;
		if ( nVote > nBestVote )
		{
			nBestVote = nVote;
			m_sName = pHit->m_sName;
			m_sCompareName = m_sName;
			ToLower.Clean( m_sCompareName );
			m_sURL = pHit->m_sURL;
		}

#ifdef _DEBUG
		nTotal ++;
#endif // _DEBUG
	}

	m_nSources = max( m_nSources, m_nTotal );

	if ( m_nFiltered && m_nSpeed )
		m_sSpeed = Settings.SmartSpeed( m_nSpeed / m_nFiltered, KiloBytes );

	assert( m_nTotal == nTotal );
}

//////////////////////////////////////////////////////////////////////
// CMatchFile add

BOOL CMatchFile::Add(CQueryHit* pHit, BOOL bForce)
{
	if ( m_nSize == 0 && pHit->m_bSize )
	{
		m_nSize = pHit->m_nSize;
	}
	else if ( m_nSize != 0 && pHit->m_bSize && m_nSize != pHit->m_nSize )
	{
		return FALSE;
	}

	if ( ! bForce )
	{
		if ( m_oSHA1 && ( pHit->m_oSHA1 || Settings.General.HashIntegrity ) )
		{
			if ( ! pHit->m_oSHA1 )
				return FALSE;
			if ( validAndUnequal( m_oSHA1, pHit->m_oSHA1 ) )
				return FALSE;
			bForce = TRUE;
		}
		else if ( !m_oSHA1 && pHit->m_oSHA1 && Settings.General.HashIntegrity && m_pHits )
		{
			return FALSE;
		}
	}

	BOOL bSubstituted = FALSE;

	if ( m_pHits )
	{
		for ( CQueryHit* pOld = m_pHits ; pOld ; pOld = pOld->m_pNext )
		{
			BOOL bName = _wcsicmp( pHit->m_sName.c_str(), pOld->m_sName.c_str() ) == 0;

			if ( ! bForce && bName ) bForce = TRUE;

			if ( bName && pHit->m_pAddress.S_un.S_addr == pOld->m_pAddress.S_un.S_addr &&
				 pHit->m_nPort == pOld->m_nPort )
			{
				*pOld = *pHit;
				delete pHit;
				pHit = pOld;
				bForce = bSubstituted = TRUE;
				break;
			}
		}

		if ( ! bForce )
			return FALSE;
	}

	if ( ! bSubstituted )
	{
		pHit->m_pNext = m_pHits;
		m_pHits = pHit;
		m_nTotal++;
	}

	if ( ! m_oSHA1 && pHit->m_oSHA1 )
	{
		m_oSHA1 = pHit->m_oSHA1;
	}

	if ( ! m_oTiger && pHit->m_oTiger )
	{
		m_oTiger = pHit->m_oTiger;
	}

	if ( ! m_oED2K && pHit->m_oED2K )
	{
		m_oED2K = pHit->m_oED2K;
	}

	if ( ! m_oBTH && pHit->m_oBTH )
	{
		m_oBTH = pHit->m_oBTH;
	}

	if ( ! m_oMD5 && pHit->m_oMD5 )
	{
		m_oMD5 = pHit->m_oMD5;
	}

	if ( ! m_bDownload && GetLibraryStatus() == TRI_UNKNOWN && HasHash() )
	{
		CRazaSingleLock pLock2( &Transfers.m_pSection );

		if ( pLock2.Lock( 50 ) )
		{
			if ( ! m_bDownload && m_oSHA1 && Downloads.FindBySHA1( m_oSHA1 ) != NULL )
			{
				m_bDownload = TRUE;
			}
			if ( ! m_bDownload && m_oTiger && Downloads.FindByTiger( m_oTiger ) != NULL )
			{
				m_bDownload = TRUE;
			}
			if ( ! m_bDownload && m_oED2K && Downloads.FindByED2K( m_oED2K ) != NULL )
			{
				m_bDownload = TRUE;
			}
			if ( ! m_bDownload && m_oBTH && Downloads.FindByBTH( m_oBTH ) != NULL )
			{
				m_bDownload = TRUE;
			}
			if ( ! m_bDownload && m_oMD5 && Downloads.FindByMD5( m_oMD5 ) != NULL )
			{
				m_bDownload = TRUE;
			}
		}
	}

	if ( pHit->m_bFiltered ) Added( pHit );

	if ( ! m_bOneValid && ! pHit->m_bBogus && pHit->m_bMatched ) m_bOneValid = TRUE;

	RefreshStatus();

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CMatchFile check

BOOL CMatchFile::Check(CQueryHit* pHit) const
{
	for ( CQueryHit* pOld = m_pHits ; pOld ; pOld = pOld->m_pNext )
	{
		if ( pOld == pHit ) return TRUE;
	}

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CMatchFile expand/collapse

BOOL CMatchFile::Expand(BOOL bExpand)
{
	if ( m_bExpanded == bExpand ) return FALSE;

	m_pList->m_nItems -= GetItemCount();
	m_bExpanded = bExpand;
	m_pList->m_nItems += GetItemCount();

	if ( ! m_bExpanded )
	{
		for ( CQueryHit* pHit = m_pHits ; pHit ; pHit = pHit->m_pNext )
		{
			if ( pHit->m_bSelected ) m_pList->Select( this, pHit, FALSE );
		}
	}

	m_pList->UpdateRange( m_pList->FileToItem( this ) );

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CMatchFile filter

uint32_t CMatchFile::Filter()
{
	m_bBusy			= TRI_UNKNOWN;
	m_bPush			= TRI_UNKNOWN;
	m_bStable		= TRI_UNKNOWN;
	m_bDRM			= FALSE;
	m_bSuspicious	= FALSE;
	m_bCollection	= FALSE;
	m_bTorrent		= FALSE;
	m_pBest			= NULL;

	for ( CQueryHit* pHit = m_pHits ; pHit ; pHit = pHit->m_pNext )
	{
		if ( m_pList->FilterHit( pHit ) )
		{
			Added( pHit );
		}
		else if ( pHit->m_bSelected )
		{
			m_pList->Select( this, pHit, FALSE );
		}
	}

	RefreshStatus();

	return GetItemCount();
}

//////////////////////////////////////////////////////////////////////
// CMatchFile averaging

void CMatchFile::Added(CQueryHit* pHit)
{
	m_pBest = pHit;

	if ( pHit->GetSources() > 0 )
	{
		if ( pHit->m_bPush == TRI_FALSE )
			m_bPush = TRI_FALSE;
		else if ( pHit->m_bPush == TRI_TRUE && m_bPush == TRI_UNKNOWN )
			m_bPush = TRI_TRUE;

		if ( pHit->m_bBusy == TRI_FALSE )
			m_bBusy = TRI_FALSE;
		else if ( pHit->m_bBusy == TRI_TRUE && m_bBusy == TRI_UNKNOWN )
			m_bBusy = TRI_TRUE;

		if ( pHit->m_bStable == TRI_TRUE )
			m_bStable = TRI_TRUE;
		else if ( pHit->m_bStable == TRI_FALSE && m_bStable == TRI_UNKNOWN )
			m_bStable = TRI_FALSE;
	}

	m_bCollection	|= ( pHit->m_bCollection && ! pHit->m_bBogus );

	BOOL bSchema;

	if ( m_pList->m_pSchema &&
		 ( bSchema = m_pList->m_pSchema->Equals( pHit->m_pSchema ) || pHit->m_oSHA1 ) != FALSE )
	{
		if ( m_pColumns == NULL )
		{
			m_nColumns = m_pList->m_nColumns;
			m_pColumns = new std::wstring[ m_nColumns ];
		}

		CSchemaMemberPtr* pMember = m_pList->m_pColumns;
		std::wstring strValue;

		for ( int32_t nCount = 0 ; nCount < m_nColumns ; nCount ++, pMember ++ )
		{
			if ( _wcsicmp( (*pMember)->m_sName.c_str(), L"SHA1" ) == 0 )
			{
				if ( pHit->m_oSHA1 )
				{
					m_pColumns[ nCount ] = m_oSHA1.toString();
				}
			}
			else if ( bSchema )
			{
				strValue = (*pMember)->GetValueFrom( pHit->m_pXML, NULL, TRUE );
				if ( strValue.length() ) m_pColumns[ nCount ] = strValue;
			}
		}
	}
	else if ( m_pColumns != NULL )
	{
		delete [] m_pColumns;
		m_pColumns = NULL;
		m_nColumns = 0;
	}

	if ( ! m_bDRM && pHit->m_pXML != NULL )
	{
		if ( pHit->m_pXML->GetAttributeValue( L"DRM" ).length() > 0 )
			m_bDRM = TRUE;
	}

	// cross-packet spam filtering
	uint32_t nBogusCount = 0;
	uint32_t nTotal = 0;
	for ( CQueryHit* pFileHits = m_pHits; pFileHits ;
			pFileHits = pFileHits->m_pNext, nTotal++ )
	{
#ifndef LAN_MODE
		if ( pFileHits->m_pNext && validAndEqual( pFileHits->m_oClientID, pFileHits->m_pNext->m_oClientID ) )
			pFileHits->m_bBogus = TRUE;
		if ( pFileHits->m_bBogus )
			nBogusCount++;
#endif // LAN_MODE
	}

	// Mark/unmark a file as suspicious depending on the percentage of the spam hits
	m_bSuspicious = (float)nBogusCount / nTotal > Settings.Search.SpamFilterThreshold / 100.0f;

	// Unshared files are suspicious. (A user is assumed to want to exclude these entirely)
	if ( CLibrary::IsBadFile( m_sName.c_str() ) )
	{
		m_bSuspicious = TRUE;
	}

	// Get extention
	if ( int32_t nExt = pHit->m_sName.rfind(  L'.'  ) + 1 )
	{
		const wchar_t* pszExt = pHit->m_sName.c_str() + nExt;

		// Set torrent bool
		if ( ( _tcsicmp( pszExt, L"torrent" ) == 0 ) ) m_bTorrent = TRUE;

		// Check if file is suspicious
		if ( ! m_bSuspicious )
		{
			// These are basically always viral or useless
			if ( ( _tcsicmp( pszExt, L"vbs" ) == 0 ) ||
				 ( _tcsicmp( pszExt, L"lnk" ) == 0 ) ||
				 ( _tcsicmp( pszExt, L"pif" ) == 0 ) )
			{
				m_bSuspicious = TRUE;
			}

			// Basic viral check. User still needs a virus scanner, but this may help. ;)
			if ( ( _tcsicmp( pszExt, L"exe" ) == 0 ) ||
				 ( _tcsicmp( pszExt, L"com" ) == 0 ) )
			{
				if ( m_nSize < 128 * 1024 )
				{
					// It's really likely to be viral.
					m_bSuspicious = TRUE;
				}
			}

			// Really common spam types
			if ( ( _tcsicmp( pszExt, L"wmv" ) == 0 ) ||
				 ( _tcsicmp( pszExt, L"wma" ) == 0 ) )
			{
				if ( m_nSize < 256 * 1024 )
				{
					// A movie file this small is very odd.
					m_bSuspicious = TRUE;
				}
			}

			// ZIP/RAR spam
			if ( ( _tcsicmp( pszExt, L"zip" ) == 0 ) ||
				 ( _tcsicmp( pszExt, L"rar" ) == 0 ) )
			{
				if ( m_nSize < 128 * 1024 )
				{
					m_bSuspicious = TRUE;
				}
				else if ( ( m_nSize < 512 * 1024 ) && ( pHit->m_bExactMatch ) )
				{
					m_bSuspicious = TRUE;
				}
			}
		}

	}

	if ( m_bDownload ) pHit->m_bDownload = TRUE;
}

//////////////////////////////////////////////////////////////////////
// CMatchFile clear new

void CMatchFile::ClearNew()
{
	m_bNew = FALSE;
	for ( CQueryHit* pHit = m_pHits ; pHit ; pHit = pHit->m_pNext )
		pHit->m_bNew = FALSE;
}

//////////////////////////////////////////////////////////////////////
// CMatchFile compare (for sort)

int32_t CMatchFile::Compare(CMatchFile* pFile) const
{
	const wchar_t* pszA = NULL, *pszB = NULL;
	int32_t x, y;

	switch ( m_pList->m_nSortColumn )
	{
	case MATCH_COL_NAME:
		x = wcscmp( m_sCompareName.c_str(), pFile->m_sCompareName.c_str() );
		break;

	case MATCH_COL_TYPE:
		pszA = _tcsrchr( m_sName.c_str(), L'.' );
		pszB = _tcsrchr( pFile->m_sName.c_str(), L'.' );
		if ( ! pszA )
			x = ( pszB ? -1 : 0 );
		else if ( ! pszB )
			x = 1;
		else
			x = _tcsicmp( pszA, pszB );
		break;

	case MATCH_COL_SIZE:
		x = ( m_nSize == pFile->m_nSize ) ? 0 : ( ( m_nSize > pFile->m_nSize ) ? 1 : -1 );
		break;

	case MATCH_COL_RATING:
		x = m_nRated ? m_nRating / m_nRated : 0;
		y = pFile->m_nRated ? pFile->m_nRating / pFile->m_nRated : 0;
		x = ( x == y ) ? 0 : ( ( x > y ) ? 1 : -1 );
		break;

	case MATCH_COL_STATUS:
		x = y = 0;
		if ( m_bPush != TRI_TRUE ) x += 4;
		if ( m_bBusy != TRI_TRUE ) x += 2;
		if ( m_bStable == TRI_TRUE ) x ++;
		if ( pFile->m_bPush != TRI_TRUE ) y += 4;
		if ( pFile->m_bBusy != TRI_TRUE ) y += 2;
		if ( pFile->m_bStable == TRI_TRUE ) y ++;
		x = ( x == y ) ? 0 : ( ( x > y ) ? 1 : -1 );
		break;

	case MATCH_COL_COUNT:
		x = ( m_nFiltered == pFile->m_nFiltered ) ? 0 : ( ( m_nFiltered > pFile->m_nFiltered ) ? 1 : -1 );
		break;

	case MATCH_COL_CLIENT:
		pszA = ( m_nFiltered == 1 ) ? m_pHits->m_pVendor->m_sName.c_str() : NULL;
		pszB= ( pFile->m_nFiltered == 1 ) ? pFile->m_pHits->m_pVendor->m_sName.c_str() : NULL;
		if ( ! pszA )
			x = ( pszB ? -1 : 0 );
		else if ( ! pszB )
			x = 1;
		else
			x = _tcsicmp( pszA, pszB );
		break;

	case MATCH_COL_TIME:
		x = ( m_pTime == pFile->m_pTime ) ? 0 : ( ( m_pTime > pFile->m_pTime ) ? 1 : -1 );
		break;

	case MATCH_COL_SPEED:
		x = m_nFiltered ? m_nSpeed / m_nFiltered : 0;
		y = pFile->m_nFiltered ? pFile->m_nSpeed / pFile->m_nFiltered : 0;
		x = ( x == y ) ? 0 : ( ( x > y ) ? 1 : -1 );
		break;

	case MATCH_COL_COUNTRY:
		pszA = ( m_nFiltered == 1 ) ? m_pHits->m_sCountry.c_str() : NULL;
		pszB = ( pFile->m_nFiltered == 1 ) ? pFile->m_pHits->m_sCountry.c_str() : NULL;
		if ( ! pszA )
			x = ( pszB ? -1 : 0 );
		else if ( ! pszB )
			x = 1;
		else
			x = _tcsicmp( pszA, pszB );
		break;

	default:
		if ( ! m_pColumns )
			x = ( pFile->m_pColumns ? -1 : 0 );
		else if ( ! pFile->m_pColumns )
			x = 1;
		else
		{
			x = ( m_pList->m_nSortColumn - MATCH_COL_MAX >= m_nColumns );
			y = ( m_pList->m_nSortColumn - MATCH_COL_MAX >= pFile->m_nColumns );
			if ( x )
				x = ( y ? 0 : -1 );
			else if ( y )
				x = 1;
			else
			{
				pszA = m_pColumns[ m_pList->m_nSortColumn - MATCH_COL_MAX ].c_str();
				pszB = pFile->m_pColumns[ m_pList->m_nSortColumn - MATCH_COL_MAX ].c_str();
				x = CLiveList::SortProc( pszA, pszB );
			}
		}
	}

	if ( x == 0 && m_pList->m_nSortColumn != MATCH_COL_NAME )
	{
		x = wcscmp( m_sCompareName.c_str(), pFile->m_sCompareName.c_str() );
		if ( x == 0 && m_pList->m_nSortColumn != MATCH_COL_COUNT )
		{
			x = ( m_nSources == pFile->m_nSources ) ? 0 : ( ( m_nSources > pFile->m_nSources ) ? -1 : 1 );
		}
		if ( m_pList->m_bSortDir == -1 )
			x = - x;
	}

	return ( x == 0 ) ? 0 : ( ( x > 0 ) ? 1 : -1 );
}

//////////////////////////////////////////////////////////////////////
// CMatchFile serialize


CQueryHit* CMatchFile::GetHits() const
{
	return m_pHits;
}

CQueryHit*	CMatchFile::GetBest() const
{
	return m_pBest;
}

/*int CMatchFile::GetRating() const
{
	int nRating = 0;

	if ( m_bPush != TRI_TRUE ) nRating += 4;
	if ( m_bBusy != TRI_TRUE ) nRating += 2;
	if ( m_bStable == TRI_TRUE ) nRating ++;

	return nRating;
}*/

uint32_t CMatchFile::GetBogusHitsCount() const
{
	uint32_t nBogusCount = 0;
	for ( CQueryHit* pHits = m_pHits; pHits ; pHits = pHits->m_pNext )
	{
		if ( pHits->m_bBogus )
			nBogusCount++;
	}
	return nBogusCount;
}

uint32_t CMatchFile::GetTotalHitsCount() const
{
	return m_nTotal;
}

uint32_t CMatchFile::GetTotalHitsSpeed() const
{
	return m_nSpeed;
}

void CMatchFile::AddHitsToXML(CXMLElement* pXML) const
{
	for ( CQueryHit* pHit = m_pHits ; pHit ; pHit = pHit->m_pNext )
	{
		if ( pHit->m_pXML != NULL )
		{
			for ( POSITION pos = pHit->m_pXML->GetAttributeIterator() ; pos ; )
			{
				CXMLAttribute* pAttribute = pHit->m_pXML->GetNextAttribute( pos );
				pXML->AddAttribute( pAttribute->GetName().c_str(), pAttribute->GetValue().c_str() );
			}
		}
	}
}

CSchemaPtr CMatchFile::GetHitsSchema() const
{
	CSchemaPtr pSchema = NULL;
	for ( CQueryHit* pHit = m_pHits ; pHit ; pHit = pHit->m_pNext )
	{
		pSchema = pHit->m_pSchema;
		if ( pSchema ) break;
	}
	return pSchema;
}

CSchemaPtr CMatchFile::AddHitsToMetadata(CMetaList& oMetadata) const
{
	CSchemaPtr pSchema = GetHitsSchema();
	if ( pSchema )
	{
		oMetadata.Setup( pSchema );

		for ( CQueryHit* pHit = m_pHits ; pHit ; pHit = pHit->m_pNext )
		{
			if ( pHit->m_pXML && pSchema->Equals( pHit->m_pSchema ) )
			{
				oMetadata.Combine( pHit->m_pXML );
			}
		}
	}
	return pSchema;
}

void CMatchFile::SetBogus( BOOL bBogus )
{
	for ( CQueryHit* pHit = m_pHits ; pHit ; pHit = pHit->m_pNext )
	{
		pHit->m_bBogus = bBogus;
	}
}

BOOL CMatchFile::ClearSelection()
{
	BOOL bChanged = FALSE;
	if ( m_bSelected )
	{
		m_bSelected = FALSE;
		bChanged = TRUE;
	}
	for ( CQueryHit* pHit = m_pHits ; pHit ; pHit = pHit->m_pNext )
	{
		if ( pHit->m_bSelected )
		{
			pHit->m_bSelected = FALSE;
			bChanged = TRUE;
		}
	}
	return bChanged;
}

BOOL CMatchFile::IsValid() const
{
	return ( m_pBest != NULL );
}

uint32_t CMatchFile::GetBestPartial() const
{
	return ( m_pBest ? m_pBest->m_nPartial : 0 );
}

int32_t CMatchFile::GetBestRating() const
{
	return ( m_pBest ? m_pBest->m_nRating : 0 );
}

IN_ADDR CMatchFile::GetBestAddress() const
{
	const IN_ADDR foo = { 0xff, 0xff, 0xff, 0xff };
	return ( m_pBest ? m_pBest->m_pAddress : foo );
}

const wchar_t* CMatchFile::GetBestVendorName() const
{
	return ( ( m_pBest && m_pBest->m_pVendor) ? m_pBest->m_pVendor->m_sName.c_str() : L"" );
}

const wchar_t* CMatchFile::GetBestCountry() const
{
	return ( m_pBest ? m_pBest->m_sCountry.c_str() : L"" );
}

CSchemaPtr CMatchFile::GetBestSchema() const
{
	return ( m_pBest ? m_pBest->m_pSchema : NULL );
}

TRISTATE CMatchFile::GetBestMeasured() const
{
	return ( m_pBest ? m_pBest->m_bMeasured : TRI_UNKNOWN );
}

BOOL CMatchFile::GetBestBrowseHost() const
{
	return ( m_pBest && m_pBest->m_bBrowseHost );
}

void CMatchFile::GetPartialTip(std::wstring& sPartial) const
{
	if ( m_nFiltered == 1 && m_pBest && m_pBest->m_nPartial )
	{
		sPartial = std::format( L"Partial Source ({:.2f}% available)", 100.0f * (float)m_pBest->m_nPartial / (float)m_nSize );
	}
	else
	{
		sPartial.clear();
	}
}

void CMatchFile::GetQueueTip(std::wstring& sQueue) const
{
	if ( m_nFiltered == 1 && m_pBest && m_pBest->m_nUpSlots )
	{
		sQueue = std::format( L"{} upload slots, {} waiting in queue", m_pBest->m_nUpSlots,
			max( 0, m_pBest->m_nUpQueue - m_pBest->m_nUpSlots ) );
	}
	else
	{
		sQueue.clear();
	}
}

void CMatchFile::GetUser(std::wstring& sUser) const
{
	if ( m_nFiltered == 1 && m_pBest )
	{
		if ( m_pBest->m_sNick.length() )
		{
			sUser = std::format( L"{} ({} - {})", 
				m_pBest->m_sNick.c_str(), 
				WideFromAscii( inet_ntoa( m_pBest->m_pAddress  ) ).c_str(), 
				m_pBest->m_pVendor->m_sName.c_str()  );
		}
		else
		{
			if ( ( m_pBest->m_nProtocol == PROTOCOL_ED2K ) && ( m_pBest->m_bPush == TRI_TRUE ) )
			{
				sUser = std::format( L"{}@{} - {}",  m_pBest->m_oClientID.begin()[2], 
					WideFromAscii( inet_ntoa( (IN_ADDR&)*m_pBest->m_oClientID.begin() ) ).c_str(), 
					m_pBest->m_pVendor->m_sName.c_str()  );
			}
			else
			{
				sUser = std::format( L"{} - {}", 
					WideFromAscii( inet_ntoa( m_pBest->m_pAddress  ) ).c_str(), 
					m_pBest->m_pVendor->m_sName.c_str()  );
			}
		}
	}
	else
	{
		sUser.clear();
	}
}

void CMatchFile::GetStatusTip( std::wstring& sStatus, COLORREF& crStatus)
{
	sStatus.clear();

	if ( GetLibraryStatus() != TRI_UNKNOWN )
	{
		CLibraryFile* pExisting = NULL;

		CQuickLock oLock( Library.m_pSection );
		if ( pExisting == NULL && m_oSHA1 )
			pExisting = LibraryMaps.LookupFileBySHA1( m_oSHA1 );
		if ( pExisting == NULL && m_oTiger )
			pExisting = LibraryMaps.LookupFileByTiger( m_oTiger );
		if ( pExisting == NULL && m_oED2K )
			pExisting = LibraryMaps.LookupFileByED2K( m_oED2K );
		if ( pExisting == NULL && m_oBTH )
			pExisting = LibraryMaps.LookupFileByBTH( m_oBTH );
		if ( pExisting == NULL && m_oMD5 )
			pExisting = LibraryMaps.LookupFileByMD5( m_oMD5 );

		if ( pExisting != NULL )
		{
			if ( pExisting->IsAvailable() )
			{
				LoadString( sStatus, IDS_TIP_EXISTS_LIBRARY );
				crStatus = RGB( 0, 128, 0 ) ;
			}
			else
			{
				LoadString( sStatus, IDS_TIP_EXISTS_DELETED );
				crStatus = RGB( 255, 0, 0 ) ;

				if ( pExisting->m_sComments.length() )
				{
					sStatus += L" (";
					sStatus += pExisting->m_sComments;
					/* Replace */ for ( size_t rpos = 0; ( rpos = sStatus.find(  L"\r\n", rpos ) ) != std::wstring::npos; ) { sStatus.replace( rpos, wcslen(  L"\r\n" ),  L"; "  ); rpos += wcslen(  L"; "  ); };

					int32_t nLen = sStatus.length();
					if ( nLen > 150 )
					{
						// Truncate string including the last word
						// but no more than 150 characters plus punctuation
						std::wstring str( sStatus.substr( 0,  150  ) );
						if ( IsCharacter( sStatus[  151  ] ) )
						{
							nLen = str.rfind(  ' '  );
							sStatus = nLen == -1 ? str : str.substr( 0,  nLen  );
						}
						sStatus += L"\x2026)";
					}
					else
						sStatus += L")";
				}
			}
		}
	}
	else if ( m_bDownload || ( m_pBest && m_pBest->m_bDownload ) )
	{
		LoadString( sStatus, IDS_TIP_EXISTS_DOWNLOAD );
		crStatus = RGB( 0, 0, 255 ) ;
	}
	else if ( ( m_pBest && m_pBest->m_bBogus ) || ! m_bOneValid )
	{
		LoadString( sStatus, IDS_TIP_BOGUS );
		crStatus = RGB( 255, 0, 0 ) ;
	}
}

TRISTATE CMatchFile::GetLibraryStatus()
{
	// TODO: Is some cache needed?

	CRazaSingleLock pLock( &Library.m_pSection );
	if (  pLock.Lock( 100 ) )
	{
		CLibraryFile* pExisting;

		if ( m_oSHA1 )
			pExisting = LibraryMaps.LookupFileBySHA1( m_oSHA1 );
		else if ( m_oTiger )
			pExisting = LibraryMaps.LookupFileByTiger( m_oTiger );
		else if ( m_oED2K )
			pExisting = LibraryMaps.LookupFileByED2K( m_oED2K );
		else if ( m_oMD5 )
			pExisting = LibraryMaps.LookupFileByMD5( m_oMD5 );
		else if ( m_oBTH )
			pExisting = LibraryMaps.LookupFileByBTH( m_oBTH );
		else
			pExisting = NULL;

		if ( pExisting )
		{
			m_bExisting = pExisting->IsAvailable() ? TRI_FALSE : TRI_TRUE;
		}
		else
		{
			if ( m_bExisting == TRI_FALSE )
				m_bExisting = TRI_TRUE;
		}
		pLock.Unlock();
	}
	return m_bExisting;
}

void CMatchFile::SanityCheck()
{
	CQueryHit* pHitPrev = NULL;
	for ( CQueryHit* pHit = m_pHits ; pHit ; )
	{
		CQueryHit* pNext = pHit->m_pNext;

		if ( Security.IsDenied( &pHit->m_pAddress ) || Security.IsDenied( this ) )
		{
			// Exclude from hits list
			if ( pHitPrev )
				pHitPrev->m_pNext = pNext;
			else
				m_pHits = pNext;
			m_nTotal--;

			// Remove hit from selected hits
			if ( m_pList )
			{
				auto it = std::find( m_pList->m_pSelectedHits.begin(), m_pList->m_pSelectedHits.end(), pHit );
				if ( it != m_pList->m_pSelectedHits.end() ) m_pList->m_pSelectedHits.erase( it );
			}

			// Remove from best hit
			if ( m_pBest == pHit )
				m_pBest = m_pHits;

			delete pHit;
		}
		else
			pHitPrev = pHit;

		pHit = pNext;
	}

	RefreshStatus();
}

void CMatchFile::Ban(int32_t nBanLength)
{
	// Ban by hit host IPs
	for ( CQueryHit* pHit = m_pHits ; pHit ; pHit = pHit->m_pNext )
	{
		pHit->Ban( nBanLength );
	}
}
