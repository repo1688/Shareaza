#include "StdAfx.h"
#include "Shareaza.h"
#include "DownloadBase.h"
#include <tinyxml2.h>
#include "ValueConv.h"

//////////////////////////////////////////////////////////////////////
// CDownloadBase construction

CDownloadBase::CDownloadBase() :
	m_bSHA1Trusted		( false )
,	m_bTigerTrusted		( false )
,	m_bED2KTrusted		( false )
,	m_bBTHTrusted		( false )
,	m_bMD5Trusted		( false )
,	m_nCookie			( 1 )
,	m_nSaveCookie		( 0 )
{
}

CDownloadBase::~CDownloadBase()
{
}

//////////////////////////////////////////////////////////////////////
// CDownloadBase modified

bool CDownloadBase::IsModified() const
{
	return ( m_nCookie != m_nSaveCookie );
}

void CDownloadBase::SetModified()
{
	++m_nCookie;
}

//////////////////////////////////////////////////////////////////////
// CDownloadBase serialize

//////////////////////////////////////////////////////////////////////
// CDownloadBase XML persistence

void CDownloadBase::ToXML(tinyxml2::XMLElement* pNode)
{
	{ std::string strVal = Conv::Utf8( m_sName ); if ( !strVal.empty() ) (pNode)->SetAttribute( "name", strVal.c_str() ); };
	(pNode)->SetAttribute( "size", (uint64_t)(m_nSize) );

	if ( m_oSHA1 ) (pNode)->SetAttribute( "sha1", Conv::Utf8( (m_oSHA1).toString< Hashes::base16Encoding >() ).c_str() );
	(pNode)->SetAttribute( "sha1Trusted", m_bSHA1Trusted );

	if ( m_oTiger ) (pNode)->SetAttribute( "tiger", Conv::Utf8( (m_oTiger).toString< Hashes::base16Encoding >() ).c_str() );
	(pNode)->SetAttribute( "tigerTrusted", m_bTigerTrusted );

	if ( m_oMD5 ) (pNode)->SetAttribute( "md5", Conv::Utf8( (m_oMD5).toString< Hashes::base16Encoding >() ).c_str() );
	(pNode)->SetAttribute( "md5Trusted", m_bMD5Trusted );

	if ( m_oED2K ) (pNode)->SetAttribute( "ed2k", Conv::Utf8( (m_oED2K).toString< Hashes::base16Encoding >() ).c_str() );
	(pNode)->SetAttribute( "ed2kTrusted", m_bED2KTrusted );

	if ( m_oBTH ) (pNode)->SetAttribute( "bth", Conv::Utf8( (m_oBTH).toString< Hashes::base16Encoding >() ).c_str() );
	(pNode)->SetAttribute( "bthTrusted", m_bBTHTrusted );
}

bool CDownloadBase::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == nullptr )
		return false;

	m_sName = Conv::Wide( (pNode)->Attribute( "name" ) );
	m_nSize = (pNode)->Unsigned64Attribute( "size", (uint64_t)SIZE_UNKNOWN );

	{ const char* pszHash = (pNode)->Attribute( "sha1" ); if ( pszHash && *pszHash ) (m_oSHA1).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };
	m_bSHA1Trusted = (pNode)->BoolAttribute( "sha1Trusted", false );

	{ const char* pszHash = (pNode)->Attribute( "tiger" ); if ( pszHash && *pszHash ) (m_oTiger).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };
	m_bTigerTrusted = (pNode)->BoolAttribute( "tigerTrusted", false );

	{ const char* pszHash = (pNode)->Attribute( "md5" ); if ( pszHash && *pszHash ) (m_oMD5).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };
	m_bMD5Trusted = (pNode)->BoolAttribute( "md5Trusted", false );

	{ const char* pszHash = (pNode)->Attribute( "ed2k" ); if ( pszHash && *pszHash ) (m_oED2K).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };
	m_bED2KTrusted = (pNode)->BoolAttribute( "ed2kTrusted", false );

	{ const char* pszHash = (pNode)->Attribute( "bth" ); if ( pszHash && *pszHash ) (m_oBTH).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };
	m_bBTHTrusted = (pNode)->BoolAttribute( "bthTrusted", false );

	return true;
}
