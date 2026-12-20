#pragma once

#include "DownloadBase.h"

class CDownloadSource;
class CQueryHit;
class CMatchFile;
class CShareazaURL;
class CXMLElement;

class CFailedSource
{
public:
	CFailedSource(LPCTSTR pszURL, bool bLocal=true, bool bOffline=false)
		: m_nTimeAdded( GetTickCount() )
		, m_nPositiveVotes( 0 )
		, m_nNegativeVotes( 0 )
		, m_sURL( pszURL )
		, m_bLocal( bLocal )
		, m_bOffline( bOffline )
	{
	}

	DWORD	m_nTimeAdded;
	int32_t		m_nPositiveVotes;
	int32_t		m_nNegativeVotes;
	CString	m_sURL;
	bool	m_bLocal;
	bool	m_bOffline;
};

class CDownloadWithSources : public CDownloadBase
{
protected:
	CDownloadWithSources();
	virtual ~CDownloadWithSources();
	
private:
	CListCompat< CDownloadSource* >	m_pSources;			// Download sources
	CListCompat< CFailedSource* >		m_pFailedSources;	// Failed source with a timestamp when added
	int32_t					m_nG1SourceCount;
	int32_t					m_nG2SourceCount;
	int32_t					m_nEdSourceCount;
	int32_t					m_nHTTPSourceCount;
	int32_t					m_nBTSourceCount;
	int32_t					m_nFTPSourceCount;
	int32_t					m_nDCSourceCount;

public:
	CXMLElement*		m_pXML;

	CString				GetSourceURLs(CListCompat< CString >* pState = NULL, int32_t nMaximum = 0, PROTOCOLID nProtocol = PROTOCOL_NULL, CDownloadSource* pExcept = NULL) const;
	CString				GetTopFailedSources(int32_t nMaximum, PROTOCOLID nProtocol);
	DWORD				GetEffectiveSourceCount() const;
	DWORD				GetSourceCount(BOOL bNoPush = FALSE, BOOL bSane = FALSE) const;
	DWORD				GetBTSourceCount(BOOL bNoPush = FALSE) const;
	DWORD				GetED2KCompleteSourceCount() const;
	BOOL				CheckSource(CDownloadSource* pSource) const;
	bool				IsFewOnlineSources() const;
	void				AddFailedSource(const CDownloadSource* pSource, bool bLocal = true, bool bOffline = false);
	void				AddFailedSource(LPCTSTR pszUrl, bool bLocal = true, bool bOffline = false);
	CFailedSource*		LookupFailedSource(LPCTSTR pszUrl, bool bReliable = false);
	void				ExpireFailedSources();
	void				ClearSources();
	void				ClearFailedSources();
	void				MergeMetadata(const CXMLElement* pXML);
	BOOL				AddSourceHit(const CQueryHit* pHit, BOOL bForce = FALSE);
	BOOL				AddSourceHit(const CMatchFile* pMatchFile, BOOL bForce = FALSE);
	BOOL				AddSourceHit(const CShareazaURL& oURL, BOOL bForce = FALSE, int32_t nRedirectionCount = 0);
	BOOL				AddSourceED2K(DWORD nClientID, WORD nClientPort, DWORD nServerIP, WORD nServerPort, const Hashes::Guid& oGUID);
    BOOL				AddSourceBT(const Hashes::BtGuid& oGUID, const IN_ADDR* pAddress, WORD nPort, BOOL bIgnoreLocalIP = FALSE);
	BOOL				AddSourceBT(const Hashes::BtGuid& oGUID, const IN6_ADDR* pAddress, WORD nPort, BOOL bIgnoreLocalIP = FALSE);
	BOOL				AddSourceURL(LPCTSTR pszURL, FILETIME* pLastSeen = NULL, int32_t nRedirectionCount = 0, BOOL bFailed = FALSE, BOOL bForce = FALSE, BOOL bPartialSame = FALSE);
	int32_t					AddSourceURLs(LPCTSTR pszURLs, BOOL bFailed = FALSE, BOOL bPartialSame = FALSE);
	// Remove source from list, add it to failed sources if bBan == TRUE
	void				RemoveSource(CDownloadSource* pSource, BOOL bBan);

	virtual BOOL		OnQueryHits(const CQueryHit* pHits);
	virtual void		Serialize(CArchive& ar, int32_t nVersion /* DOWNLOAD_SER_VERSION */);
	COLORREF			GetSourceColour();
	// Get source iterator (first source position)
	POSITION			GetIterator() const;
	// Get next source
	CDownloadSource*	GetNext(POSITION& rPosition) const;
	// Get source count
	INT_PTR				GetCount() const;

	bool				HasMetadata() const;

protected:
	BOOL				AddSource(const CShareazaFile* pHit, BOOL bForce);
	void				RemoveOverlappingSources(QWORD nOffset, QWORD nLength);
	BOOL				AddSourceInternal(CDownloadSource* pSource);
	void				SortSource(CDownloadSource* pSource, BOOL bTop);
	void				SortSource(CDownloadSource* pSource);
	// Add new source to list, updating counters
	void				InternalAdd(CDownloadSource* pSource);
	// Remove existing source from list, updating counters
	void				InternalRemove(CDownloadSource* pSource);

	void				VoteSource(LPCTSTR pszUrl, bool bPositively);
};
