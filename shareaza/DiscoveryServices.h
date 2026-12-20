#pragma once

#include "HttpRequest.h"


#define DSGnutellaTCP		"gnutella1:host:"
#define DSGnutella2TCP		"gnutella2:host:"
#define DSGnutellaUDPHC		"uhc:"
#define DSGnutella2UDPKHL	"ukhl:"

// TODO: Remove Network locks
// TODO: Add support for concurrent webcache requests


class CDiscoveryService
{
public:
	enum Type
	{
		dsNull,
		dsGnutella,			// 'U' - Bootstrap and UDP Discovery Service
		dsWebCache,			// '1'/'2'/'M' - G1 service/G2 service/Multi-network service
		dsServerMet,		// 'D' - eDonkey service
		dsBlocked,			// 'X' - Blocked service
		dsDCHubList			// 'C' - DC++ service
	};

	enum SubType
	{
		dsOldBootStrap,
		dsGnutellaTCP,		// "gnutella1:host:" - DSGnutellaTCP
		dsGnutella2TCP,		// "gnutella2:host:" - DSGnutella2TCP
		dsGnutellaUDPHC,	// "uhc:"			 - DSGnutellaUDPHC
		dsGnutella2UDPKHL	// "ukhl:"			 - DSGnutella2UDPKHL
	};

	CDiscoveryService(Type nType = dsNull, LPCTSTR pszAddress = NULL);
	virtual ~CDiscoveryService();

	Type		m_nType;
	CString		m_sAddress;
	BOOL		m_bGnutella2;			// Webcache supports Gnutella 2
	BOOL		m_bGnutella1;			// Webcache supports Gnutella
	DWORD		m_tCreated;
	DWORD		m_tAccessed;
	DWORD		m_nAccesses;
	DWORD		m_tUpdated;
	DWORD		m_nUpdates;
	DWORD		m_nHosts;
	DWORD		m_nTotalHosts;
	DWORD		m_nURLs;
	DWORD		m_nTotalURLs;
	DWORD		m_nFailures;
	DWORD		m_nAccessPeriod;
	DWORD		m_nUpdatePeriod;
	SubType		m_nSubType;
	IN_ADDR		m_pAddress;
	WORD		m_nPort;
	CString		m_sPong;

	void		Remove(BOOL bCheck = TRUE);
	void		OnSuccess();
	void		OnFailure();
	void		OnCopyGiven();			//Used in Datagrams.cpp

private:
	void		OnAccess();
	void		OnGivenHosts();
	void		OnHostAdd(int32_t nCount = 1);
	void		OnURLAdd(int32_t nCount = 1);
	void		Serialize(CArchive& ar, int32_t nVersion);
	BOOL		ResolveGnutella(BOOL bForced);

	friend class CDiscoveryServices;	
};

class CDiscoveryServices : public CThreadImpl
{
public:
	CDiscoveryServices();
	virtual ~CDiscoveryServices();
	
	enum Mode
	{
		wcmHosts,			// Query G1 service/G2 service/Multi-network service for hosts
		wcmCaches,			// Query G1 service/G2 service/Multi-network service for caches
		wcmUpdate,			// Update web cache (also includes advertising of a random web cache)
		wcmSubmit,			// Advertise web cache to a random web cache
		wcmServerMet,		// Query eDonkey service
		wcmDCHubList		// Query DC++ service
	};

protected:
	CListCompat< CDiscoveryService* > m_pList;
	CHttpRequest		m_pRequest;
	CDiscoveryService*	m_pWebCache;
	Mode				m_nWebCache;
	CDiscoveryService*	m_pSubmit;
	PROTOCOLID			m_nLastQueryProtocol;		// Protocol that was queried most recently
	DWORD				m_tUpdated;					// Time a webcache was last updated
	PROTOCOLID			m_nLastUpdateProtocol;		// Protocol that had a service update most recently
	BOOL				m_bFirstTime;
	DWORD				m_tExecute;					// Time the Execute() function was last run
	DWORD				m_tQueried;					// Time a webcache/MET was last queried

public:
	POSITION			GetIterator() const;
	CDiscoveryService*	GetNext(POSITION& pos) const;
	BOOL				Check(const CDiscoveryService* pService, CDiscoveryService::Type nType = CDiscoveryService::dsNull) const;
	BOOL				Add(CDiscoveryService* pService);
	BOOL				Add(LPCTSTR pszAddress, CDiscoveryService::Type nType, PROTOCOLID nProtocol = PROTOCOL_NULL);
	BOOL				CheckMinimumServices();
//	DWORD				MetQueried() const;
	DWORD				LastExecute() const;
	CDiscoveryService*	GetByAddress(LPCTSTR pszAddress) const;
	CDiscoveryService*	GetByAddress(const IN_ADDR* pAddress, WORD nPort, CDiscoveryService::SubType nSubType );
	BOOL				Load();
	BOOL				Save();
	BOOL				Update();
	BOOL				Execute(PROTOCOLID nProtocol = PROTOCOL_NULL, USHORT nForceDiscovery = FALSE);
	void				ExecuteBootstraps(PROTOCOLID nProtocol = PROTOCOL_NULL);
	void				Stop();
	void				Clear();
	BOOL				Query(CDiscoveryService* pService, Mode nMode);
	void				OnResolve(PROTOCOLID nProtocol, LPCTSTR szAddress, const IN_ADDR* pAddress = NULL, WORD nPort = 0);

protected:
	void				Remove(CDiscoveryService* pService, BOOL bCheck = TRUE);
	DWORD				GetCount(CDiscoveryService::Type nType = CDiscoveryService::dsNull, PROTOCOLID nProtocol = PROTOCOL_NULL) const;
	BOOL				CheckWebCacheValid(LPCTSTR pszAddress);
	int32_t					ExecuteBootstraps(int32_t nCount, BOOL bUDP = FALSE, PROTOCOLID nProtocol = PROTOCOL_NULL);
	void				Serialize(CArchive& ar);
	BOOL				RequestRandomService(PROTOCOLID nProtocol);	
	CDiscoveryService*  GetRandomService(PROTOCOLID nProtocol);
	CDiscoveryService*	GetRandomWebCache(PROTOCOLID nProtocol, BOOL bWorkingOnly, CDiscoveryService* pExclude = NULL, BOOL bForUpdate = FALSE);
	BOOL				RequestWebCache(BOOL bForced, CDiscoveryService* pService, Mode nMode, PROTOCOLID nProtocol = PROTOCOL_NULL);
	void				OnRun();
	BOOL				RunWebCacheGet(BOOL bCache);
	BOOL				RunWebCacheUpdate();
	BOOL				RunWebCacheFile();
	BOOL				SendWebCacheRequest(const CString& strURL);
	BOOL				EnoughServices() const;
	void				AddDefaults();
	void				MergeURLs();

	friend class CDiscoveryService;

private:
	CDiscoveryServices(const CDiscoveryServices&);
	CDiscoveryServices& operator=(const CDiscoveryServices&);
};

extern CDiscoveryServices DiscoveryServices;
