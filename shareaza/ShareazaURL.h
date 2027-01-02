#pragma once

#include "DiscoveryServices.h"
#include "QuerySearch.h"

class CBTInfo;


class CShareazaURL : public CShareazaFile
{
public:
	CShareazaURL(const wchar_t* pszURL = nullptr);
	CShareazaURL(CBTInfo* pTorrent);
	CShareazaURL(const CShareazaURL& pURL);
	virtual ~CShareazaURL();

	enum URI_TYPE
	{
		uriNull, uriSource, uriDownload, uriSearch, uriHost, uriBrowse, uriDiscovery, uriCommand
	};

	PROTOCOLID			m_nProtocol;
	URI_TYPE			m_nAction;
	CBTInfo*					m_pTorrent;
	std::wstring				m_sAddress;
	in_addr				m_pAddress;
	in6_addr			m_pAddressIPv6;
	uint16_t				m_nPort;
	in_addr				m_pServerAddress;
	in6_addr			m_pIPv6ServerAddress;
	uint16_t				m_nServerPort;
	std::wstring				m_sLogin;
	std::wstring				m_sPassword;
	Hashes::BtGuid		m_oBTC;

	// Parse URL list
	bool	Parse(const std::wstring& sText, std::list< std::wstring >& pURLs, bool bResolve = false);
	// Parse single URL
	bool	Parse(const wchar_t* pszURL, bool bResolve = true);
	// Construct CQuerySearch object
	CQuerySearchPtr ToQuery() const;

	CDiscoveryService::Type	GetDiscoveryService() const
	{
		return (CDiscoveryService::Type)(int32_t)m_nSize;
	}

protected:
	void	Clear();

	bool	ParseRoot(const wchar_t* pszURL, bool bResolve);
	// http://[user[:password]@]host[:port]/[filepath], where {filepath} is a regular path or "/uri-res/N2R?hash"
	bool	ParseHTTP(const wchar_t* pszURL, bool bResolve);
	// https://[user[:password]@]host[:port]/[filepath], where {filepath} is a regular path or "/uri-res/N2R?hash"
	bool	ParseHTTPS(const wchar_t* pszURL, bool bResolve);
	// ftp://[user[:password]@]host[:port][/path]
	bool	ParseFTP(const wchar_t* pszURL, bool bResolve, bool bFTPS = false);
	bool	ParseFTPS(const wchar_t* pszURL, bool bResolve);
	// ed2kftp://[client_id@]address:port/{md4_hash}/{size}/
	bool	ParseED2KFTP(const wchar_t* pszURL, bool bResolve);
	// dchub://[login@]address:port/[filepath], where {filepath} can be a regular path or "files.xml.bz2" or "TTH:tiger_hash/size/"
	bool	ParseDCHub(const wchar_t* pszURL, bool bResolve);
	// btc://address:port/[{node_guid}]/{btih_hash}/
	bool	ParseBTC(const wchar_t* pszURL, bool bResolve);
	// magnet:?{params}
	bool	ParseMagnet(const wchar_t* pszURL);
	// Host
	//	shareaza:[//]{verb}{[user@]address[:port]}, where {verb} is "" (empty), "host:", "hub:", "server:", "browse:" or "btnode:"
	// WebCache
	//	shareaza:[//]gwc:{url}[?nets={net_list}], where {net_list} is "gnutella" or "gnutella2"
	// ServerMet
	//	shareaza:[//]meturl:{url}
	// Discovery
	//	shareaza:[//]{verb}{url}, where {verb} is "uhc:", "ukhl:", "gnutella1:host:" or "gnutella2:host:"
	// URL
	//	shareaza:[//]url:{nested_url}
	bool	ParseShareaza(const wchar_t* pszURL);
	bool	ParseShareazaHost(const wchar_t* pszURL, bool bBrowse = false, PROTOCOLID nProtocol = PROTOCOL_G2);
	bool	ParseShareazaFile(const wchar_t* pszURL);
	bool	ParseDiscovery(const wchar_t* pszURL, int32_t nType);
	// ed2k://|file|{name}|{size}|{md4_hash}|/
	// ed2k://|server|{address}|{port}|/
	// ed2k://|search|{query}|/
	bool	ParseDonkey(const wchar_t* pszURL);
	bool	ParseDonkeyFile(const wchar_t* pszURL);
	bool	ParseDonkeyServer(const wchar_t* pszURL);
	// mp2p://[|]file|{name}|{size}|{sha1_hash}/
	bool	ParsePiolet(const wchar_t* pszURL);
	bool	ParsePioletFile(const wchar_t* pszURL);
};
