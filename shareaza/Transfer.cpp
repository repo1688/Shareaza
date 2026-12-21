#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Transfers.h"
#include "Transfer.h"


//////////////////////////////////////////////////////////////////////
// CTransfer construction

CTransfer::CTransfer(PROTOCOLID nProtocol)
	: CConnection		( nProtocol )
	, m_pServer			( SOCKADDR_IN() )
	, m_nRunCookie		( 0 )
	, m_nState			( 0 )
	, m_nBandwidth		( 0ul )
	, m_nOffset			( SIZE_UNKNOWN )
	, m_nLength			( SIZE_UNKNOWN )
	, m_nPosition		( 0 )
	, m_tRequest		( 0 )
{
	m_pServer.sin_family = AF_INET;
}

CTransfer::~CTransfer()
{
	assert( ! IsValid() );
	if ( IsValid() ) Close();
}

//////////////////////////////////////////////////////////////////////
// CTransfer operations

BOOL CTransfer::ConnectTo(const IN_ADDR* pAddress, uint16_t nPort)
{
	m_nState = 0;

	if ( CConnection::ConnectTo( pAddress, nPort ) )
	{
		Transfers.Add( this );
		return TRUE;
	}

	return FALSE;
}

BOOL CTransfer::ConnectToIPv6(const IN6_ADDR* pAddress, uint16_t nPort)
{
	m_nState = 0;

	if ( CConnection::ConnectTo( pAddress, nPort ) )
	{
		Transfers.Add( this );
		return TRUE;
	}

	return FALSE;
}

BOOL CTransfer::SSLConnectTo(const IN_ADDR* pAddress, uint16_t nPort)
{
	m_nState = 0;

	if (CConnection::SSLConnectTo(pAddress, nPort))
	{
		Transfers.Add(this);
		return TRUE;
	}

	return FALSE;
}

BOOL CTransfer::SSLConnectToIPv6(const IN6_ADDR* pAddress, uint16_t nPort)
{
	m_nState = 0;

	if (CConnection::SSLConnectTo(pAddress, nPort))
	{
		Transfers.Add(this);
		return TRUE;
	}

	return FALSE;
}

void CTransfer::AttachTo(CConnection* pConnection)
{
	CConnection::AttachTo( pConnection );
	Transfers.Add( this );
}

void CTransfer::Close(UINT nError)
{
	Transfers.Remove( this );
	CConnection::Close( nError );
}

//////////////////////////////////////////////////////////////////////
// CTransfer HTTP headers

void CTransfer::ClearHeaders()
{
	m_pHeaderName.clear();
	m_pHeaderValue.clear();
}

BOOL CTransfer::OnHeaderLine(std::wstring& strHeader, std::wstring& strValue)
{
	m_pHeaderName.push_back( strHeader );
	m_pHeaderValue.push_back( strValue );

	return CConnection::OnHeaderLine( strHeader, strValue );
}
