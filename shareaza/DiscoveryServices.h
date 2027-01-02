#pragma once

#include "HttpRequest.h"

namespace tinyxml2 { class XMLElement; }


#define DSGnutellaTCP		L"gnutella1:host:"
#define DSGnutella2TCP		L"gnutella2:host:"
#define DSGnutellaUDPHC		L"uhc:"
#define DSGnutella2UDPKHL	L"ukhl:"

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

	CDiscoveryService(Type nType = dsNull, const wchar_t* pszAddress = nullptr);
	virtual ~CDiscoveryService();

	Type		m_nType;
	std::wstring		m_sAddress;
	bool		m_bGnutella2;			// Webcache supports Gnutella 2
	bool		m_bGnutella1;			// Webcache supports Gnutella
	uint64_t		m_tCreated;
	uint64_t		m_tAccessed;
	uint32_t		m_nAccesses;
	uint64_t		m_tUpdated;
	uint32_t		m_nUpdates;
	uint32_t		m_nHosts;
	uint32_t		m_nTotalHosts;
	uint32_t		m_nURLs;
	uint32_t		m_nTotalURLs;
	uint32_t		m_nFailures;
	uint32_t		m_nAccessPeriod;
	uint32_t		m_nUpdatePeriod;
	SubType		m_nSubType;
	in_addr		m_pAddress;
	uint16_t		m_nPort;
	std::wstring		m_sPong;

	void		Remove(bool bCheck = true);
	void		OnSuccess();
	void		OnFailure();
	void		OnCopyGiven();			//Used in Datagrams.cpp
	void		ToXML(tinyxml2::XMLElement* pNode) const;
	void		FromXML(const tinyxml2::XMLElement* pNode);

private:
	void		OnAccess();
	void		OnGivenHosts();
	void		OnHostAdd(int32_t nCount = 1);
	void		OnURLAdd(int32_t nCount = 1);
	bool		ResolveGnutella(bool bForced);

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
	std::list< CDiscoveryService* > m_pList;
	CHttpRequest		m_pRequest;
	CDiscoveryService*	m_pWebCache;
	Mode				m_nWebCache;
	CDiscoveryService*	m_pSubmit;
	PROTOCOLID			m_nLastQueryProtocol;		// Protocol that was queried most recently
	uint64_t				m_tUpdated;					// Time a webcache was last updated
	PROTOCOLID			m_nLastUpdateProtocol;		// Protocol that had a service update most recently
	bool				m_bFirstTime;
	uint64_t				m_tExecute;					// Time the Execute() function was last run
	uint64_t				m_tQueried;					// Time a webcache/MET was last queried

public:
	const std::list< CDiscoveryService* >& GetList() const { return m_pList; }
	bool				Check(const CDiscoveryService* pService, CDiscoveryService::Type nType = CDiscoveryService::dsNull) const;
	bool				Add(CDiscoveryService* pService);
	bool				Add(const wchar_t* pszAddress, CDiscoveryService::Type nType, PROTOCOLID nProtocol = PROTOCOL_NULL);
	bool				CheckMinimumServices();
//	DWORD				MetQueried() const;
	uint32_t				LastExecute() const;
	CDiscoveryService*	GetByAddress(const wchar_t* pszAddress) const;
	CDiscoveryService*	GetByAddress(const in_addr* pAddress, uint16_t nPort, CDiscoveryService::SubType nSubType );
	bool				Load();
	bool				Save();
	void			ToXML(tinyxml2::XMLElement* pNode);
	bool			FromXML(const tinyxml2::XMLElement* pNode);
	bool				Update();
	bool				Execute(PROTOCOLID nProtocol = PROTOCOL_NULL, uint16_t nForceDiscovery = false);
	void				ExecuteBootstraps(PROTOCOLID nProtocol = PROTOCOL_NULL);
	void				Stop();
	void				Clear();
	void				OnResolve(PROTOCOLID nProtocol, const wchar_t* szAddress, const in_addr* pAddress = nullptr, uint16_t nPort = 0);

protected:
	void				Remove(CDiscoveryService* pService, bool bCheck = true);
	uint32_t				GetCount(CDiscoveryService::Type nType = CDiscoveryService::dsNull, PROTOCOLID nProtocol = PROTOCOL_NULL) const;
	bool				CheckWebCacheValid(const wchar_t* pszAddress);
	int32_t					ExecuteBootstraps(int32_t nCount, bool bUDP = false, PROTOCOLID nProtocol = PROTOCOL_NULL);
	bool				RequestRandomService(PROTOCOLID nProtocol);	
	CDiscoveryService*  GetRandomService(PROTOCOLID nProtocol);
	CDiscoveryService*	GetRandomWebCache(PROTOCOLID nProtocol, bool bWorkingOnly, CDiscoveryService* pExclude = nullptr, bool bForUpdate = false);
	bool				RequestWebCache(bool bForced, CDiscoveryService* pService, Mode nMode, PROTOCOLID nProtocol = PROTOCOL_NULL);
	void				OnRun();
	bool				RunWebCacheGet(bool bCache);
	bool				RunWebCacheUpdate();
	bool				RunWebCacheFile();
	bool				SendWebCacheRequest(const std::wstring& strURL);
	bool				EnoughServices() const;
	void				AddDefaults();
	void				AddServiceByType(wchar_t chType, const std::wstring& strService, int32_t& nCount);
	void				MergeURLs();

	friend class CDiscoveryService;

private:
	CDiscoveryServices(const CDiscoveryServices&);
};

extern CDiscoveryServices DiscoveryServices;
