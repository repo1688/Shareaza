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
class CMetaList;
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
	CRazaMutex			m_pSection;
	std::wstring			m_sFilter;
	BOOL			m_bFilterBusy;
	BOOL			m_bFilterComments;
	BOOL			m_bFilterPartial;
	BOOL			m_bFilterPush;
	BOOL			m_bFilterUnstable;
	BOOL			m_bFilterReject;
	BOOL			m_bFilterLocal;
	BOOL			m_bFilterBogus;
	BOOL			m_bFilterDRM;
	BOOL			m_bFilterAdult;
	BOOL			m_bFilterSuspicious;
	BOOL			m_bRegExp;
	std::wstring			m_sRegexPattern;
	QWORD			m_nFilterMinSize;
	QWORD			m_nFilterMaxSize;
	uint32_t			m_nFilterSources;
	int32_t				m_nSortColumn;
	BOOL			m_bSortDir;
	CSchemaPtr		m_pSchema;
	BOOL			m_bNew;
	CResultFilters*	m_pResultFilters;
	CMatchFile**	m_pFiles;				// File list
	uint32_t			m_nFiles;				// File list size
	uint32_t			m_nItems;				// Total number of visible items (filtered files + expanded hits)
	uint32_t			m_nFilteredFiles;		// Total number of filtered files
	uint32_t			m_nFilteredHits;		// Total number of filtered files hits
	uint32_t			m_nGnutellaHits;		// Total number of filtered files hits got by G1/G2
	uint32_t			m_nED2KHits;			// Total number of filtered files hits got by ED2K
	BOOL			m_bUpdated;
	uint32_t			m_nUpdateMin;
	uint32_t			m_nUpdateMax;
	CListCompat< CMatchFile* > m_pSelectedFiles;
	CListCompat< CQueryHit* > m_pSelectedHits;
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
	void		AddHits(const CQueryHit* pHits, const CQuerySearch* pFilter = NULL);
	uint32_t		FileToItem(CMatchFile* pFile);
	void		Clear();
	BOOL		Select(CMatchFile* pFile, CQueryHit* pHit, BOOL bSelected = TRUE);
	CMatchFile*	GetSelectedFile(BOOL bFromHit = FALSE) const;
	CQueryHit*	GetSelectedHit() const;
	INT_PTR		GetSelectedCount() const;
	BOOL		ClearSelection();
	void		Filter();
	std::wstring		CreateRegExpFilter(const std::wstring& strPattern);
	void		SelectSchema(CSchemaPtr pSchema, CSchemaMemberList* pColumns);
	void		SetSortColumn(int32_t nColumn = -1, BOOL bDirection = FALSE);
	void		UpdateRange(uint32_t nMin = 0, uint32_t nMax = 0xFFFFFFFF);
	void		ClearUpdated();
	void		ClearNew();
	void		SanityCheck();

protected:
	CMatchFile* FindFileAndAddHit(CQueryHit* pHit, const findType nFindFlag, FILESTATS* Stats);
	void		InsertSorted(CMatchFile* pFile);
	BOOL		FilterHit(CQueryHit* pHit);
	
	friend class CMatchFile;

};


class CMatchFile : public CShareazaFile
{
public:
	CMatchFile(CMatchList* pList, CQueryHit* pHit = NULL);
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
	std::wstring		m_sSize;
	TRISTATE	m_bBusy;
	TRISTATE	m_bPush;
	TRISTATE	m_bStable;
	uint32_t		m_nSpeed;
	std::wstring		m_sSpeed;
	int32_t			m_nRating;				// Total value of all ratings
	int32_t			m_nRated;				// Number of ratings received
	BOOL		m_bDRM;					// Appears to have DRM
	BOOL		m_bSuspicious;			// Appears to be a suspicious file (small exe, vbs, etc)
	BOOL		m_bCollection;			// Appears to be a collection
	BOOL		m_bTorrent;				// Appears to be a torrent
	BOOL		m_bExpanded;
	BOOL		m_bSelected;
	BOOL		m_bDownload;
	BOOL		m_bNew;
	BOOL		m_bOneValid;
	std::wstring*	m_pColumns;
	int32_t			m_nColumns;
	CTime		m_pTime;				// Found time

	BOOL		Add(CQueryHit* pHit, BOOL bForce = FALSE);
	BOOL		Check(CQueryHit* pHit) const;
	BOOL		Expand(BOOL bExpand = TRUE);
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
	uint32_t		GetBogusHitsCount() const;

	// Count Hits
	uint32_t		GetTotalHitsCount() const;

	// Sum Hits speeds
	uint32_t		GetTotalHitsSpeed() const;

	// Get first available Hits Schema
	CSchemaPtr	GetHitsSchema() const;

	// Change Hits bogus status
	void		SetBogus( BOOL bBogus = TRUE );

	// Clear selection of file itself and all Hits
	BOOL		ClearSelection();

	// File has hits
	BOOL		IsValid() const;

	// Get partial count of best Hit
	uint32_t		GetBestPartial() const;
	
	// Get rating of best Hit
	int32_t			GetBestRating() const;

	// Get address of best Hit
	IN_ADDR		GetBestAddress() const;

	// Get vendor name of best Hit
	const wchar_t*		GetBestVendorName() const;

	// Get country code of best Hit
	const wchar_t*		GetBestCountry() const;

	// Get schema of best Hit
	CSchemaPtr	GetBestSchema() const;
	
	// Get measured of best Hit
	TRISTATE	GetBestMeasured() const;

	// Get browse host flag of best Hit
	BOOL		GetBestBrowseHost() const;
	
	// Is this file known (i.e. exist in Library)?
	// TRI_UNKNOWN	- Not
	// TRI_FALSE		- Yes
	// TRI_TRUE		- Yes, Ghost
	TRISTATE	GetLibraryStatus();

	// Get some data for interface
	void		GetQueueTip(std::wstring& sPartial) const;
	void		GetPartialTip(std::wstring& sQueue) const;
	void		GetUser(std::wstring& sUser) const;
	void		GetStatusTip(std::wstring& sStatus, COLORREF& crStatus);

	// Output some data
	void		AddHitsToXML(CXMLElement* pXML) const;
	CSchemaPtr	AddHitsToMetadata(CMetaList& oMetadata) const;

	void		SanityCheck();

protected:
	CQueryHit*	m_pHits;
	CQueryHit*	m_pBest;
	TRISTATE	m_bLibraryStatus;
	TRISTATE	m_bExisting;

	void		Added(CQueryHit* pHit);
};
