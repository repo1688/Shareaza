#pragma once

#include "DiscoveryServices.h"
#include "QuerySearch.h"

class CBTInfo;


class CShareazaURL : public CShareazaFile
{
public:
	CShareazaURL(const wchar_t* pszURL = NULL);
	CShareazaURL(CBTInfo* pTorrent);
	CShareazaURL(const CShareazaURL& pURL);
	virtual ~CShareazaURL();

	enum URI_TYPE
	{
		uriNull, uriSource, uriDownload, uriSearch, uriHost, uriBrowse, uriDiscovery, uriCommand
	};

	PROTOCOLID			m_nProtocol;
	URI_TYPE			m_nAction;
	std::unique_ptr< CBTInfo >	m_pTorrent;
	std::wstring				m_sAddress;
	IN_ADDR				m_pAddress;
	IN6_ADDR			m_pAddressIPv6;
	uint16_t				m_nPort;
	IN_ADDR				m_pServerAddress;
	IN6_ADDR			m_pIPv6ServerAddress;
	uint16_t				m_nServerPort;
	std::wstring				m_sLogin;
	std::wstring				m_sPassword;
	Hashes::BtGuid		m_oBTC;

	// Parse URL list
	BOOL	Parse(const std::wstring& sText, CListCompat< std::wstring >& pURLs, BOOL bResolve = FALSE);
	// Parse single URL
	BOOL	Parse(const wchar_t* pszURL, BOOL bResolve = TRUE);
	// Construct CQuerySearch object
	CQuerySearchPtr ToQuery() const;

	CDiscoveryService::Type	GetDiscoveryService() const
	{
		return (CDiscoveryService::Type)(int32_t)m_nSize;
	}

protected:
	void	Clear();

	BOOL	ParseRoot(const wchar_t* pszURL, BOOL bResolve);
	// http://[user[:password]@]host[:port]/[filepath], where {filepath} is a regular path or "/uri-res/N2R?hash"
	BOOL	ParseHTTP(const wchar_t* pszURL, BOOL bResolve);
	// https://[user[:password]@]host[:port]/[filepath], where {filepath} is a regular path or "/uri-res/N2R?hash"
	BOOL	ParseHTTPS(const wchar_t* pszURL, BOOL bResolve);
	// ftp://[user[:password]@]host[:port][/path]
	BOOL	ParseFTP(const wchar_t* pszURL, BOOL bResolve, BOOL bFTPS = FALSE);
	BOOL	ParseFTPS(const wchar_t* pszURL, BOOL bResolve);
	// ed2kftp://[client_id@]address:port/{md4_hash}/{size}/
	BOOL	ParseED2KFTP(const wchar_t* pszURL, BOOL bResolve);
	// dchub://[login@]address:port/[filepath], where {filepath} can be a regular path or "files.xml.bz2" or "TTH:tiger_hash/size/"
	BOOL	ParseDCHub(const wchar_t* pszURL, BOOL bResolve);
	// btc://address:port/[{node_guid}]/{btih_hash}/
	BOOL	ParseBTC(const wchar_t* pszURL, BOOL bResolve);
	// magnet:?{params}
	BOOL	ParseMagnet(const wchar_t* pszURL);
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
	BOOL	ParseShareaza(const wchar_t* pszURL);
	BOOL	ParseShareazaHost(const wchar_t* pszURL, BOOL bBrowse = FALSE, PROTOCOLID nProtocol = PROTOCOL_G2);
	BOOL	ParseShareazaFile(const wchar_t* pszURL);
	BOOL	ParseDiscovery(const wchar_t* pszURL, int32_t nType);
	// ed2k://|file|{name}|{size}|{md4_hash}|/
	// ed2k://|server|{address}|{port}|/
	// ed2k://|search|{query}|/
	BOOL	ParseDonkey(const wchar_t* pszURL);
	BOOL	ParseDonkeyFile(const wchar_t* pszURL);
	BOOL	ParseDonkeyServer(const wchar_t* pszURL);
	// mp2p://[|]file|{name}|{size}|{sha1_hash}/
	BOOL	ParsePiolet(const wchar_t* pszURL);
	BOOL	ParsePioletFile(const wchar_t* pszURL);
};
