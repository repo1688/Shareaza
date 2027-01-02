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
	CFailedSource(const wchar_t* pszURL, bool bLocal=true, bool bOffline=false)
		: m_nPositiveVotes( 0 )
		, m_nNegativeVotes( 0 )
		, m_sURL( pszURL )
		, m_bLocal( bLocal )
		, m_bOffline( bOffline )
	{
	}

	int32_t		m_nPositiveVotes;
	int32_t		m_nNegativeVotes;
	std::wstring	m_sURL;
	bool	m_bLocal;
	bool	m_bOffline;
};

class CDownloadWithSources : public CDownloadBase
{
protected:
	CDownloadWithSources();
	virtual ~CDownloadWithSources();
	
private:
	std::list< CDownloadSource* >	m_pSources;			// Download sources
	std::list< CFailedSource* >		m_pFailedSources;	// Failed source with a timestamp when added
	int32_t					m_nG1SourceCount;
	int32_t					m_nG2SourceCount;
	int32_t					m_nEdSourceCount;
	int32_t					m_nHTTPSourceCount;
	int32_t					m_nBTSourceCount;
	int32_t					m_nFTPSourceCount;
	int32_t					m_nDCSourceCount;

public:
	CXMLElement*		m_pXML;

	std::wstring				GetSourceURLs(std::list< std::wstring >* pState = nullptr, int32_t nMaximum = 0, PROTOCOLID nProtocol = PROTOCOL_NULL, CDownloadSource* pExcept = nullptr) const;
	std::wstring				GetTopFailedSources(int32_t nMaximum, PROTOCOLID nProtocol);
	uint32_t				GetEffectiveSourceCount() const;
	uint32_t				GetSourceCount(bool bNoPush = false, bool bSane = false) const;
	uint32_t				GetBTSourceCount(bool bNoPush = false) const;
	uint32_t				GetED2KCompleteSourceCount() const;
	bool				CheckSource(CDownloadSource* pSource) const;
	bool				IsFewOnlineSources() const;
	void				AddFailedSource(const CDownloadSource* pSource, bool bLocal = true, bool bOffline = false);
	void				AddFailedSource(const wchar_t* pszUrl, bool bLocal = true, bool bOffline = false);
	CFailedSource*		LookupFailedSource(const wchar_t* pszUrl, bool bReliable = false);
	void				ClearSources();
	void				MergeMetadata(const CXMLElement* pXML);
	bool				AddSourceHit(const CQueryHit* pHit, bool bForce = false);
	bool				AddSourceHit(const CMatchFile* pMatchFile, bool bForce = false);
	bool				AddSourceHit(const CShareazaURL& oURL, bool bForce = false, int32_t nRedirectionCount = 0);
	bool				AddSourceED2K(uint32_t nClientID, uint16_t nClientPort, uint32_t nServerIP, uint16_t nServerPort, const Hashes::Guid& oGUID);
    bool				AddSourceBT(const Hashes::BtGuid& oGUID, const in_addr* pAddress, uint16_t nPort, bool bIgnoreLocalIP = false);
	bool				AddSourceBT(const Hashes::BtGuid& oGUID, const in6_addr* pAddress, uint16_t nPort, bool bIgnoreLocalIP = false);
	bool				AddSourceURL(const wchar_t* pszURL, const std::chrono::system_clock::time_point* pLastSeen = nullptr, int32_t nRedirectionCount = 0, bool bFailed = false, bool bForce = false, bool bPartialSame = false);
	int32_t					AddSourceURLs(const wchar_t* pszURLs, bool bFailed = false, bool bPartialSame = false);
	bool				AddPreConnectSources();
	// Remove source from list, add it to failed sources if bBan == TRUE
	void				RemoveSource(CDownloadSource* pSource, bool bBan);

	virtual bool		OnQueryHits(const CQueryHit* pHits);
	void				ToXML(tinyxml2::XMLElement* pNode);
	bool				FromXML(const tinyxml2::XMLElement* pNode);
	const std::list< CDownloadSource* >& GetList() const;
	// Get source count
	intptr_t				GetCount() const;

	bool				HasMetadata() const;

protected:
	bool				AddSource(const CShareazaFile* pHit, bool bForce);
	void				RemoveOverlappingSources(uint64_t nOffset, uint64_t nLength);
	bool				AddSourceInternal(CDownloadSource* pSource);
	void				SortSource(CDownloadSource* pSource, bool bTop);
	void				SortSource(CDownloadSource* pSource);
	// Add new source to list, updating counters
	void				InternalAdd(CDownloadSource* pSource);
	// Remove existing source from list, updating counters
	void				InternalRemove(CDownloadSource* pSource);

	void				VoteSource(const wchar_t* pszUrl, bool bPositively);
};
