#pragma once

// History:
// 18 - Removed preview fields from CQueryHit and CMatchFile
// 15 - added CQueryHit::m_sNick for DC++ hits (ryo-oh-ki)
// 16 - added CQueryHit::m_pAddressIPv6 (ivan386)
// 17 - added CMatchList::m_bFilterComments and CMatchList::m_bFilterPartial (ivan386)

#include "ShareazaFile.h"
#include "Schema.h"

#define MATCH_COL_NAME		0
#define MATCH_COL_TYPE		1
#define MATCH_COL_SIZE		2
#define MATCH_COL_RATING	3
#define MATCH_COL_STATUS	4
#define MATCH_COL_COUNT		5
#define MATCH_COL_SPEED		6
#define MATCH_COL_CLIENT	7
#define MATCH_COL_TIME		8
#define MATCH_COL_COUNTRY	9
#define MATCH_COL_MAX		10

class CQuerySearch;
class CQueryHit;
class CMatchFile;
class CResultFilters;
class CDownload;
class CXMLElement;

typedef struct
{
	bool	bHadSHA1;
	bool	bHadTiger;
	bool	bHadED2K;
	bool	bHadBTH;
	bool	bHadMD5;
} FILESTATS;

class CMatchList
{
public:
	CMatchList();
	virtual ~CMatchList();
	
public:
	std::recursive_timed_mutex			m_pSection;
	std::wstring			m_sFilter;
	bool			m_bFilterBusy;
	bool			m_bFilterComments;
	bool			m_bFilterPartial;
	bool			m_bFilterPush;
	bool			m_bFilterUnstable;
	bool			m_bFilterReject;
	bool			m_bFilterLocal;
	bool			m_bFilterBogus;
	bool			m_bFilterDRM;
	bool			m_bFilterSuspicious;
	bool			m_bRegExp;
	std::wstring			m_sRegexPattern;
	uint64_t			m_nFilterMinSize;
	uint64_t			m_nFilterMaxSize;
	uint32_t			m_nFilterSources;
	int32_t				m_nSortColumn;
	bool			m_bSortDir;
	CSchemaPtr		m_pSchema;
	bool			m_bNew;
	CResultFilters*	m_pResultFilters;
	CMatchFile**	m_pFiles;				// File list
	uint32_t			m_nFiles;				// File list size
	std::list< CMatchFile* > m_pSelectedFiles;
	std::list< CQueryHit* > m_pSelectedHits;
protected:
	uint32_t			m_nBuffer;
	CMatchFile**	m_pSizeMap;
	CMatchFile**	m_pMapSHA1;
	CMatchFile**	m_pMapTiger;
	CMatchFile**	m_pMapED2K;
	CMatchFile**	m_pMapBTH;
	CMatchFile**	m_pMapMD5;
	wchar_t*			m_pszFilter;
	CSchemaMemberPtr* m_pColumns;
	int32_t				m_nColumns;

	enum findType
	{
		fSHA1	= 0,
		fTiger	= 1,
		fED2K	= 2,
		fSize	= 3,
		fBTH	= 4,
		fMD5	= 5
	};
	
public:
	void		UpdateStats();
	uint32_t		FileToItem(CMatchFile* pFile);
	void		Clear();
	bool		Select(CMatchFile* pFile, CQueryHit* pHit, bool bSelected = true);
	bool		ClearSelection();
	void		Filter();
	std::wstring		CreateRegExpFilter(const std::wstring& strPattern);
	void		SetSortColumn(int32_t nColumn = -1, bool bDirection = false);
	void		UpdateRange(uint32_t nMin = 0, uint32_t nMax = 0xFFFFFFFF);
	void		ClearUpdated();
	void		ClearNew();
	void		SanityCheck();

protected:
	bool		FilterHit(CQueryHit* pHit);
	
	friend class CMatchFile;

};


class CMatchFile : public CShareazaFile
{
public:
	CMatchFile(CMatchList* pList, CQueryHit* pHit = nullptr);
	virtual ~CMatchFile();
	
public:
	std::wstring		m_sCompareName;			// File name for comparing (clean, lowercase)
	CMatchList*	m_pList;
	uint32_t		m_nTotal;
	uint32_t		m_nFiltered;
	uint32_t		m_nSources;
	CMatchFile*	m_pNextSize;
	CMatchFile*	m_pNextSHA1;
	CMatchFile*	m_pNextTiger;
	CMatchFile*	m_pNextED2K;
	CMatchFile*	m_pNextBTH;
	CMatchFile*	m_pNextMD5;
	TRISTATE	m_bBusy;
	TRISTATE	m_bPush;
	TRISTATE	m_bStable;
	uint32_t		m_nSpeed;
	std::wstring		m_sSpeed;
	int32_t			m_nRating;				// Total value of all ratings
	int32_t			m_nRated;				// Number of ratings received
	bool		m_bDRM;					// Appears to have DRM
	bool		m_bSuspicious;			// Appears to be a suspicious file (small exe, vbs, etc)
	bool		m_bCollection;			// Appears to be a collection
	bool		m_bTorrent;				// Appears to be a torrent
	bool		m_bExpanded;
	bool		m_bSelected;
	bool		m_bDownload;
	bool		m_bNew;
	bool		m_bOneValid;
	std::wstring*	m_pColumns;
	int32_t			m_nColumns;
	time_t		m_pTime;				// Found time

	bool		Add(CQueryHit* pHit, bool bForce = false);
	bool		Check(CQueryHit* pHit) const;
	inline int32_t	Compare(CMatchFile* pFile) const;
	void		Ban(int32_t nBanLength);	// Ban by hashes and by hit host IPs
	
	inline uint32_t GetFilteredCount()
	{
		return ( ! m_pList || ! m_pBest ||
			( m_pList->m_bFilterDRM && m_bDRM ) ||
			( m_pList->m_bFilterSuspicious && m_bSuspicious ) ||
			( m_pList->m_nFilterSources > m_nSources ) ||
			( m_pList->m_bFilterLocal && GetLibraryStatus() == TRI_FALSE ) ) ?
			0 : m_nFiltered;
	}
	
	inline uint32_t GetItemCount()
	{
		uint32_t nFiltered = GetFilteredCount();
		if ( nFiltered == 0 )
			return 0;
		else if ( nFiltered == 1 || ! m_bExpanded )
			return 1;
		else
			return nFiltered + 1;
	}

//	int			GetRating() const;
	uint32_t		Filter();
	void		ClearNew();

	// Access to Hits list first element.
	// Use with CAUTION. If Hit was changed then certainly call RefreshStatus().
	CQueryHit*	GetHits() const;

	// Access to best Hit.
	// Use with CAUTION. If Hit was changed then certainly call RefreshStatus().
	CQueryHit*	GetBest() const;

	// Refresh file status in accord with Hits list. Updates:
	// m_sName, m_sURL, m_nRating, m_nRated, m_nFiltered, m_nSources,
	// m_nSpeed and m_sSpeed members.
	void		RefreshStatus();

	// Count bogus status setted Hits

	// Count Hits
	uint32_t		GetTotalHitsCount() const;

	// Sum Hits speeds

	// Get first available Hits Schema

	// Change Hits bogus status

	// Clear selection of file itself and all Hits
	bool		ClearSelection();

	// File has hits
	bool		IsValid() const;

	// Get partial count of best Hit
	
	// Get rating of best Hit

	// Get address of best Hit

	// Get vendor name of best Hit

	// Get country code of best Hit

	// Get schema of best Hit
	
	// Get measured of best Hit

	// Get browse host flag of best Hit
	
	// Is this file known (i.e. exist in Library)?
	// TRI_UNKNOWN	- Not
	// TRI_FALSE		- Yes
	// TRI_TRUE		- Yes, Ghost
	TRISTATE	GetLibraryStatus();

	// Get some data for interface

	// Output some data

	void		SanityCheck();

protected:
	CQueryHit*	m_pHits;
	CQueryHit*	m_pBest;
	TRISTATE	m_bExisting;

	void		Added(CQueryHit* pHit);
};
