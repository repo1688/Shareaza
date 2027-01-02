#include "StdAfx.h"

#include "Shareaza.h"

#include "Buffer.h"

#include "Settings.h"

#include "Security.h"

#include "ShareazaFile.h"

#include "QuerySearch.h"

#include "XML.h"

#include <tinyxml2.h>

#include "ValueConv.h"

static void ApplyBanLength(CSecureRule* pRule, int32_t nBanLength, uint32_t tNow)
{
	switch ( nBanLength )
	{
	case banSession:
	pRule->m_nExpire	= CSecureRule::srSession;
	pRule->m_sComment	= L"Session Ban";
	break;
	case ban5Mins:
	pRule->m_nExpire	= tNow + 300;
	pRule->m_sComment	= L"Temp Ignore";
	break;
	case ban30Mins:
	pRule->m_nExpire	= tNow + 1800;
	pRule->m_sComment	= L"Temp Ignore";
	break;
	case ban2Hours:
	pRule->m_nExpire	= tNow + 7200;
	pRule->m_sComment	= L"Temp Ignore";
	break;
	case banWeek:
	pRule->m_nExpire	= tNow + 604800;
	pRule->m_sComment	= L"Client Block";
	break;
	case banForever:
	pRule->m_nExpire	= CSecureRule::srIndefinite;
	pRule->m_sComment	= L"Ban";
	break;
	default:
	pRule->m_nExpire	= CSecureRule::srSession;
	pRule->m_sComment	= L"Session Ban";
	}
}

CSecurity Security;

namespace

{

	// Remove expired rules from a snapshot so callers can iterate m_pRules directly.

	void ExpireRules(std::list< CSecureRule* >& pRules, uint32_t tNow)

	{

		std::list< CSecureRule* > pExpired;

		for ( CSecureRule* pRule : pRules )

		{

			if ( pRule->IsExpired( tNow ) )

				pExpired.push_back( pRule );

		}

		for ( CSecureRule* pRule : pExpired )

		{

			pRules.remove( pRule );

			delete pRule;

		}

	}

	// Apply a matched rule and return TRUE when it decided the verdict.

	bool EvaluateRule(CSecureRule* pRule, uint32_t tNow, bool bPenalty, bool& bDenied)

	{

		pRule->m_nToday ++;

		pRule->m_nEver ++;

		if ( bPenalty &&

			pRule->m_nExpire > CSecureRule::srSession &&

			pRule->m_nExpire < tNow + 300 )

			// Add 5 min penalty for early access

			pRule->m_nExpire = tNow + 300;

		if ( pRule->m_nAction == CSecureRule::srAccept )

		{

			bDenied = false;

			return true;

		}

		if ( pRule->m_nAction == CSecureRule::srDeny )

		{

			bDenied = true;

			return true;

		}

		return false;

	}

}

//////////////////////////////////////////////////////////////////////

// CSecurity construction

CSecurity::CSecurity()

{

	m_bDenyPolicy = false;

}

CSecurity::~CSecurity()

{

	Clear();

}

//////////////////////////////////////////////////////////////////////

// CSecurity rule access

intptr_t CSecurity::GetCount() const

{

	return m_pRules.size() + m_pIPRules.size();

}

bool CSecurity::Check(CSecureRule* pRule) const

{

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	return pRule != nullptr && GetGUID( pRule->m_pGUID ) != nullptr;

}

CSecureRule* CSecurity::GetGUID(const Hashes::Guid& pGUID) const

{

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	for ( CSecureRule* pRule : m_pRules )

	{

		if ( pRule->m_pGUID == pGUID ) return pRule;

	}

	for ( CAddressRuleMap::const_iterator i = m_pIPRules.begin(); i != m_pIPRules.end(); ++i )

	{

		if( (*i).second->m_pGUID == pGUID ) return (*i).second;

	}

	return nullptr;

}

//////////////////////////////////////////////////////////////////////

// CSecurity rule modification

void CSecurity::Add(CSecureRule* pRule)

{

	{

		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		pRule->MaskFix();

		// If an address rule is added, the mask fix is performed and the miss cache is cleared either in whole or just the relevant address

		// erase does support ranges but this should cover auto bans and get reasonable performance without tripping on incorrect masks

		if ( pRule->m_nType == CSecureRule::srAddress )

		{

			if ( *(uint32_t*)pRule->m_nMask == 0xffffffff )

			{

				m_Cache.erase( *(uint32_t*)pRule->m_nIP );

			}

			else

			{

				m_Cache.clear();

			}

		}

		else if ( pRule->m_nType == CSecureRule::srAddressIPv6 )

		{

			if ( pRule->m_nIPv6PrefixLen == 128 )

			{

				m_CacheIPv6.erase( pRule->m_nIPv6 );

			}

			else

			{

				m_CacheIPv6.clear();

			}

		}

		// special treatment for single IP security rules

		if ( pRule->m_nType == CSecureRule::srAddress &&

			*(uint32_t*)pRule->m_nMask == 0xffffffff )

		{

			CAddressRuleMap::iterator i = m_pIPRules.find( *(uint32_t*)pRule->m_nIP );

			if ( i == m_pIPRules.end() )

			{

				m_pIPRules[ *(uint32_t*)pRule->m_nIP ] = pRule;

			}

			else if ( (*i).second != pRule )

			{

				// replace old rule with new one.

				CSecureRule* pOldRule = (*i).second;

				(*i).second = pRule;

				delete pOldRule;

			}

		}

		else if ( pRule->m_nType == CSecureRule::srAddressIPv6 &&

			pRule->m_nIPv6PrefixLen == 128 )

		{

			CAddressIPv6RuleMap::iterator i = m_pIPv6Rules.find( pRule->m_nIPv6 );

			if ( i == m_pIPv6Rules.end() )

			{

				m_pIPv6Rules[ pRule->m_nIPv6 ] = pRule;

			}

			else if ( (*i).second != pRule )

			{

				// replace old rule with new one.

				CSecureRule* pOldRule = (*i).second;

				(*i).second = pRule;

				delete pOldRule;

			}

		}

		else // default procedure for everything else

		{

			CSecureRule* pExistingRule = GetGUID( pRule->m_pGUID );

			if ( pExistingRule == nullptr )

			{

				m_pRules.push_front( pRule );

			}

			else if ( pExistingRule != pRule )

			{

				*pExistingRule = *pRule;

				delete pRule;

			}

		}

	}

	// Check all lists for newly denied hosts

	PostCoreEvent( CORE_SANITY_CHECK );

}

void CSecurity::Remove(CSecureRule* pRule)

{

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	auto it = std::find( m_pRules.begin(), m_pRules.end(), pRule );

	if ( it != m_pRules.end() )

	{

		m_pRules.erase( it );

	}

	// this also accounts for double entries.

	if ( pRule->m_nType == CSecureRule::srAddress )

	{

		pRule->MaskFix();

		if ( pRule->m_nType == CSecureRule::srAddress &&

			*(uint32_t*)pRule->m_nMask == 0xffffffff )

		{

			CAddressRuleMap::const_iterator i = m_pIPRules.find( *(uint32_t*)pRule->m_nIP );

			if ( i != m_pIPRules.end() )

			{

				m_pIPRules.erase( i );

			}

		}

	}

	delete pRule;

}

void CSecurity::Clear()

{

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	for ( auto& [key, pComplain] : m_Complains )

	{

		delete pComplain;

	}

	m_Complains.clear();

	for ( CSecureRule* pRule : m_pRules )

	{

		delete pRule;

	}

	m_pRules.clear();

	for ( CAddressRuleMap::const_iterator i = m_pIPRules.begin(); i != m_pIPRules.end(); ++i )

	{

		delete (*i).second;

	}

	m_pIPRules.clear();

	m_Cache.clear();

}

//////////////////////////////////////////////////////////////////////

// CSecurity ban

void CSecurity::Ban(const CShareazaFile* pFile, int32_t nBanLength, bool bMessage, const wchar_t* szComment)

{

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );

	ExpireRules( m_pRules, tNow );

	for ( CSecureRule* pRule : m_pRules )

	{

		if ( pRule->Match( pFile ) && pRule->m_nAction == CSecureRule::srDeny )

		{

			if ( ( nBanLength == banWeek ) && ( pRule->m_nExpire < tNow + 604000 ) )

			{

				pRule->m_nExpire = tNow + 604800;

			}

			else if ( ( nBanLength == banForever ) && ( pRule->m_nExpire != CSecureRule::srIndefinite ) )

			{

				pRule->m_nExpire = CSecureRule::srIndefinite;

			}

			return;

		}

	}

	CSecureRule* pRule = new CSecureRule();

	pRule->m_nAction = CSecureRule::srDeny;

ApplyBanLength( pRule, nBanLength, tNow );

	if ( szComment )

		pRule->m_sComment = szComment;

	if ( pFile && ( pFile->m_oSHA1 || pFile->m_oED2K || pFile->m_oTiger ||

		pFile->m_oMD5 || pFile->m_oBTH ) )

	{

		pRule->m_nType = CSecureRule::srContentAny;

		pRule->SetContentWords(

			( pFile->m_oSHA1  ? pFile->m_oSHA1.toUrn()  + L" " : std::wstring() ) +

			( pFile->m_oED2K  ? pFile->m_oED2K.toUrn()  + L" " : std::wstring() ) +

			( pFile->m_oTiger ? pFile->m_oTiger.toUrn() + L" " : std::wstring() ) +

			( pFile->m_oMD5   ? pFile->m_oMD5.toUrn()   + L" " : std::wstring() ) +

			( pFile->m_oBTH   ? pFile->m_oBTH.toUrn()             : std::wstring() ) );

	}

	Add( pRule );

}

void CSecurity::Ban(const in_addr* pAddress, int32_t nBanLength, bool bMessage, const wchar_t* szComment)

{

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );

	CAddressRuleMap::const_iterator i = m_pIPRules.find( *(uint32_t*)pAddress );

	if ( i != m_pIPRules.end() )

	{

		CSecureRule* pIPRule = (*i).second;

		if ( pIPRule->m_nAction == CSecureRule::srDeny )

		{

			if ( ( nBanLength == banWeek ) && ( pIPRule->m_nExpire < tNow + 604000 ) )

			{

				pIPRule->m_nExpire = tNow + 604800;

			}

			else if ( ( nBanLength == banForever ) && ( pIPRule->m_nExpire != CSecureRule::srIndefinite ) )

			{

				pIPRule->m_nExpire = CSecureRule::srIndefinite;

			}

			return;

		}

	}

	CSecureRule* pIPRule = new CSecureRule();

	pIPRule->m_nAction	= CSecureRule::srDeny;

	pIPRule->m_nType	= CSecureRule::srAddress;

ApplyBanLength( pIPRule, nBanLength, tNow );

	if ( szComment )

		pIPRule->m_sComment = szComment;

	std::memcpy( pIPRule->m_nIP, pAddress, sizeof pIPRule->m_nIP );

	Add( pIPRule );

	if ( bMessage )

	{

	}

}

void CSecurity::Ban(const in6_addr* pAddress, int32_t nBanLength, bool bMessage, const wchar_t* szComment)

{

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );

	CAddressIPv6RuleMap::const_iterator i = m_pIPv6Rules.find( *pAddress );

	if ( i != m_pIPv6Rules.end() )

	{

		CSecureRule* pIPRule = (*i).second; 

		if ( pIPRule->m_nAction == CSecureRule::srDeny )

		{

			if ( ( nBanLength == banWeek ) && ( pIPRule->m_nExpire < tNow + 604000 ) )

			{

				pIPRule->m_nExpire = tNow + 604800;

			}

			else if ( ( nBanLength == banForever ) && ( pIPRule->m_nExpire != CSecureRule::srIndefinite ) )

			{

				pIPRule->m_nExpire = CSecureRule::srIndefinite;

			}

			return;

		}

	}

	CSecureRule* pIPRule = new CSecureRule();

	pIPRule->m_nAction	= CSecureRule::srDeny;

	pIPRule->m_nType	= CSecureRule::srAddressIPv6;

ApplyBanLength( pIPRule, nBanLength, tNow );

	if ( szComment )

		pIPRule->m_sComment = szComment;

	pIPRule->m_nIPv6 = *pAddress;

	Add( pIPRule );

	if ( bMessage )

	{

	}

}

//////////////////////////////////////////////////////////////////////

// CSecurity complain

bool CSecurity::Complain(const in_addr* pAddress, int32_t nBanLength, int32_t nExpire, int32_t nCount)

{

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	uint32_t nNow = static_cast< uint32_t >( time( nullptr ) );

	CComplain* pComplain = nullptr;

	auto itC = m_Complains.find( pAddress->s_addr );

	if ( itC != m_Complains.end() )

	{

		pComplain = itC->second;

		if ( pComplain->m_nExpire < nNow )

		{

			pComplain->m_nScore = 1;

		}

		else

		{

			pComplain->m_nScore ++;

			if ( pComplain->m_nScore > nCount )

			{

				m_Complains.erase( pAddress->s_addr );

				delete pComplain;

				Ban( pAddress, nBanLength );

				return true;

			}

		}

	}

	else

	{

		pComplain = new CComplain;

		pComplain->m_nScore = 1;

		m_Complains[ pAddress->s_addr ] = pComplain;

	}

	pComplain->m_nExpire = nNow + nExpire;

	return false;

}

//////////////////////////////////////////////////////////////////////

// CSecurity access check

bool CSecurity::IsDenied(const in_addr* pAddress)

{

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	uint32_t nNow = static_cast< uint32_t >( time( nullptr ) );

	// First check the fast IP lookup map.

	CAddressRuleMap::const_iterator i = m_pIPRules.find( *(uint32_t*)pAddress );

	if ( i != m_pIPRules.end() )

	{

		CSecureRule* pIPRule = (*i).second;

		if ( pIPRule->IsExpired( nNow ) )

		{

			m_pIPRules.erase( i );

		}

		else

		{

			pIPRule->m_nToday ++;

			pIPRule->m_nEver ++;

			if ( pIPRule->m_nExpire > CSecureRule::srSession && pIPRule->m_nExpire < nNow + 300 )

				// Add 5 min penalty for early access

				pIPRule->m_nExpire = nNow + 300;

			if ( pIPRule->m_nAction == CSecureRule::srAccept )

				return false;

			else if ( pIPRule->m_nAction == CSecureRule::srDeny )

				return true;

		}

	}

	// Second, check the miss cache if the IP has already been checked and found to be OK.

	// if the address is in cache, it is a miss and no lookup is needed

	if ( m_Cache.count( *(uint32_t*) pAddress ) )

		return m_bDenyPolicy;

	// Third, check whether the IP is still stored in one of the old rules or the IP range blocking rules.

	bool bDenied = false;

	ExpireRules( m_pRules, nNow );

	for ( CSecureRule* pRule : m_pRules )

	{

		if ( pRule->Match( pAddress ) && EvaluateRule( pRule, nNow, true, bDenied ) )

			return bDenied;

	}

	// If the IP is clean, add it to the miss cache

	m_Cache.insert( *(uint32_t*) pAddress );

	// In this case, return our default policy

	return m_bDenyPolicy;

}

bool CSecurity::IsDenied(const in6_addr* pAddress)

{

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	uint32_t nNow = static_cast< uint32_t >( time( nullptr ) );

	// First check the fast IP lookup map.

	CAddressIPv6RuleMap::const_iterator i = m_pIPv6Rules.find( *pAddress );

	if ( i != m_pIPv6Rules.end() )

	{

		CSecureRule* pIPRule = (*i).second;

		if ( pIPRule->IsExpired( nNow ) )

		{

			m_pIPv6Rules.erase( i );

		}

		else

		{

			pIPRule->m_nToday ++;

			pIPRule->m_nEver ++;

			if ( pIPRule->m_nExpire > CSecureRule::srSession && pIPRule->m_nExpire < nNow + 300 )

				// Add 5 min penalty for early access

				pIPRule->m_nExpire = nNow + 300;

			if ( pIPRule->m_nAction == CSecureRule::srAccept )

				return false;

			else if ( pIPRule->m_nAction == CSecureRule::srDeny )

				return true;

		}

	}

	// Second, check the miss cache if the IP has already been checked and found to be OK.

	// if the address is in cache, it is a miss and no lookup is needed

	if ( m_CacheIPv6.count( *pAddress ) )

		return m_bDenyPolicy;

	// Third, check whether the IP is still stored in one of the old rules or the IP range blocking rules.

	bool bDenied = false;

	ExpireRules( m_pRules, nNow );

	for ( CSecureRule* pRule : m_pRules )

	{

		if ( pRule->Match( pAddress ) && EvaluateRule( pRule, nNow, true, bDenied ) )

			return bDenied;

	}

	// If the IP is clean, add it to the miss cache

	m_CacheIPv6.insert( *pAddress );

	return false;

}

bool CSecurity::IsDenied(const wchar_t* pszContent)

{

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );

	bool bDenied = false;

	ExpireRules( m_pRules, tNow );

	for ( CSecureRule* pRule : m_pRules )

	{

		if ( pRule->Match( pszContent ) && EvaluateRule( pRule, tNow, true, bDenied ) )

			return bDenied;

	}

	return m_bDenyPolicy;

}

//////////////////////////////////////////////////////////////////////

// CSecurity check file size, hash

bool CSecurity::IsDenied(const CShareazaFile* pFile)

{

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );

	bool bDenied = false;

	ExpireRules( m_pRules, tNow );

	for ( CSecureRule* pRule : m_pRules )

	{

		if ( pRule->Match( pFile ) && EvaluateRule( pRule, tNow, true, bDenied ) )

			return bDenied;

	}

	return m_bDenyPolicy;

}

bool CSecurity::IsDenied(const CQuerySearch* pQuery, const std::wstring& strContent)

{

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	uint32_t tNow = static_cast< uint32_t >( time( nullptr ) );

	bool bDenied = false;

	ExpireRules( m_pRules, tNow );

	for ( CSecureRule* pRule : m_pRules )

	{

		if ( pRule->Match( pQuery, strContent ) && EvaluateRule( pRule, tNow, false, bDenied ) )

			return bDenied;

	}

	return m_bDenyPolicy;

}

//////////////////////////////////////////////////////////////////////

// CSecurity expire

//////////////////////////////////////////////////////////////////////

// CSecurity load and save

bool CSecurity::Load()

{

	std::wstring strFile = Settings.General.UserPath + L"\\Data\\Security.dat";

	// New format: semantic XML document

	if ( RazaPathFileExists( strFile.c_str() ) )

	{

		tinyxml2::XMLDocument* pDoc = LoadXMLDocument( strFile );

		if ( pDoc != nullptr )

		{

			bool bLoaded = false;

			try

			{

				bLoaded = FromXML( pDoc->RootElement() );

			}

			catch ( const CRazaException& )

			{

			// Ignore parse errors (malformed data)

		}

			delete pDoc;

		pDoc = nullptr;

			return bLoaded ? true : false;

		}

	}

	// Not valid XML

	return false;

}

bool CSecurity::Save()

{

	std::wstring strTemp = Settings.General.UserPath + L"\\Data\\Security.tmp";

	std::wstring strFile = Settings.General.UserPath + L"\\Data\\Security.dat";

	tinyxml2::XMLDocument oDoc;

	oDoc.Clear();

	oDoc.InsertEndChild( oDoc.NewDeclaration( "xml version=\"1.0\" encoding=\"utf-8\"" ) );

	tinyxml2::XMLElement* pRoot = oDoc.NewElement( "security" );

	oDoc.InsertEndChild( pRoot );

	try

	{

		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		ToXML( pRoot );

	}

	catch ( const CRazaException& )

	{

		{ uv_fs_t oFs76 = {}; if ( strTemp.c_str() ) { uv_fs_unlink( nullptr, &oFs76, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs76 ); } }

		return false;

	}

	if ( ! SaveXMLDocument( oDoc, strTemp ) )

	{

		{ uv_fs_t oFs77 = {}; if ( strTemp.c_str() ) { uv_fs_unlink( nullptr, &oFs77, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs77 ); } }

		return false;

	}

	uv_fs_t oFsM21 = {}; const int nResM21 = uv_fs_rename( nullptr, &oFsM21, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), RazaUtf16ToUtf8( strFile.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFsM21 ); if ( nResM21 != 0 )

	{

		{ uv_fs_t oFs78 = {}; if ( strTemp.c_str() ) { uv_fs_unlink( nullptr, &oFs78, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs78 ); } }

		return false;

	}

	return true;

}

//////////////////////////////////////////////////////////////////////

// CSecurity XML

const wchar_t* CSecurity::xmlns = L"http://www.shareaza.com/schemas/Security.xsd";

CXMLElement* CSecurity::ToXML(bool bRules)

{

	CXMLElement* pXML = new CXMLElement( nullptr, L"security" );

	pXML->AddAttribute( L"xmlns", CSecurity::xmlns );

	if ( bRules )

	{

		for ( CSecureRule* pRule : m_pRules )

		{

			pXML->AddElement( pRule->ToXML() );

		}

		for ( CAddressRuleMap::const_iterator i = m_pIPRules.begin(); i != m_pIPRules.end(); ++i )

		{

			pXML->AddElement( (*i).second->ToXML() );

		}

	}

	return pXML;

}

bool CSecurity::FromXML(CXMLElement* pXML)

{

	if ( ! pXML->IsNamed( L"security" ) ) return false;

	int32_t nCount = 0;

	for ( auto pos = pXML->GetElements().begin() ; pos != pXML->GetElements().end() ; )

	{

		CXMLElement* pElement = *pos++;

		if ( pElement->IsNamed( L"rule" ) )

		{

			std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

			CSecureRule* pRule	= nullptr;

			std::wstring strGUID		= pElement->GetAttributeValue( L"guid" );

			bool bExisting		= false;

			Hashes::Guid pGUID;

			if ( Hashes::fromGuid( &pGUID[ 0 ], strGUID.c_str() ) )

			{

				if ( ( pRule = GetGUID( pGUID ) ) != nullptr ) bExisting = true;

				if ( pRule == nullptr )

				{

					pRule = new CSecureRule( false );

					pRule->m_pGUID = pGUID;

				}

			}

			else

			{

				pRule = new CSecureRule();

			}

			if ( pRule->FromXML( pElement ) )

			{

				if ( ! bExisting )

				{

					pRule->MaskFix();

					// special treatment for single IP security rules

					if ( pRule->m_nType == CSecureRule::srAddress &&

						*(uint32_t*)pRule->m_nMask == 0xffffffff )

					{

						m_pIPRules[ *(uint32_t*)pRule->m_nIP ] = pRule;

					}

					else

					{

						m_pRules.push_back( pRule );

					}

				}

				nCount++;

			}

			else

			{

				if ( ! bExisting ) delete pRule;

			}

		}

	}

	return nCount > 0;

}

//////////////////////////////////////////////////////////////////////

// CSecurity import

bool CSecurity::Import(const wchar_t* pszFile)

{

	CBuffer pBuffer;

	uv_file hFile;
	{ uv_fs_t oFs79 = {}; hFile = uv_fs_open( nullptr, &oFs79, RazaUtf16ToUtf8( pszFile ).c_str(), UV_FS_O_RDONLY, 0, nullptr ); uv_fs_req_cleanup( &oFs79 ); }

	if ( hFile == -1 ) return false;

	int64_t nSize;
	{ uv_fs_t oFs80 = {}; const int nRes80 = uv_fs_fstat( nullptr, &oFs80, hFile, nullptr ); nSize = nRes80 < 0 ? -1 : static_cast< int64_t >( oFs80.statbuf.st_size ); uv_fs_req_cleanup( &oFs80 ); }

	pBuffer.EnsureBuffer( nSize > 0 ? static_cast< uint32_t >( nSize ) : 0 );

	pBuffer.m_nLength = nSize > 0 ? static_cast< uint32_t >( nSize ) : 0;

	int64_t nRead;
	{ uv_fs_t oFs81 = {}; uv_buf_t oBuf81 = uv_buf_init( reinterpret_cast< char* >( pBuffer.m_pBuffer ), static_cast< unsigned int >( pBuffer.m_nLength ) ); nRead = ( (hFile) < 0 || (pBuffer.m_nLength) == 0 ) ? -1 : uv_fs_read( nullptr, &oFs81, hFile, &oBuf81, 1, -1, nullptr ); uv_fs_req_cleanup( &oFs81 ); }

	if ( nRead < 0 )

		CRazaFileException::ThrowOsError( static_cast< uint32_t >( errno ) );

	pBuffer.m_nLength = static_cast< uint32_t >( nRead );

	{ uv_fs_t oFs82 = {}; if ( (hFile) >= 0 ) { uv_fs_close( nullptr, &oFs82, hFile, nullptr ); uv_fs_req_cleanup( &oFs82 ); } }

	CXMLElement* pXML = CXMLElement::FromBytes( pBuffer.m_pBuffer, pBuffer.m_nLength, true );

	bool bResult = false;

	if ( pXML != nullptr )

	{

		bResult = FromXML( pXML );

		delete pXML;

	}

	else

	{

		std::wstring strLine;

		while ( pBuffer.ReadLine( strLine ) )

		{

			strLine.erase( 0, strLine.find_first_not_of( L" \t\r\n" ) );

			strLine.erase( strLine.find_last_not_of( L" \t\r\n" ) + 1 );

			if ( strLine.empty() ) continue;

			if ( strLine[  0  ] == ';' ) continue;

			CSecureRule* pRule = new CSecureRule();

			if ( pRule->FromGnucleusString( strLine ) )

			{

				std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

				pRule->MaskFix();

				// special treatment for single IP security rules

				if ( pRule->m_nType == CSecureRule::srAddress &&

					*(uint32_t*)pRule->m_nMask == 0xffffffff )

				{

					m_pIPRules[ *(uint32_t*) pRule->m_nIP ] = pRule;

				}

				else

				{

					m_pRules.push_back( pRule );

				}

				bResult = true;

			}

			else

			{

				delete pRule;

			}

		}

	}

	// Check all lists for newly denied hosts

	PostCoreEvent( CORE_SANITY_CHECK );

	return bResult;

}

bool CSecurity::IsClientBad(const std::wstring& sUserAgent) const

{

	// No user agent- assume bad

	if ( sUserAgent.empty() )							return true; // They allowed to connect but no searches were performed

	// Bad/unapproved versions of Shareaza

	// Really obsolete versions of Shareaza should be blocked. (they may have bad settings)

	if ( const wchar_t* szVersion = StrIStr( sUserAgent.c_str(), L"shareaza" ) )

	{

		szVersion += 8;

		if ( StrIStr( szVersion, L" 0." ) )			return true;

		if ( StrIStr( szVersion, L" 1." ) )			return true;	// There can be some 1.x versions of the real Shareaza but most are fakes

		if ( StrIStr( szVersion, L" 2.0" ) )		return true;	// There is also a Shareaza rip-off that identify as Shareaza 2.0.0.0 (The real Shareaza 2.0.0.0 is so old and bad)

		if ( StrIStr( szVersion, L" 3.0" ) )		return true;

		if ( StrIStr( szVersion, L" 3.1" ) )		return true;

		if ( StrIStr( szVersion, L" 3.2" ) )		return true;

		if ( StrIStr( szVersion, L" 3.3" ) )		return true;

		if ( StrIStr( szVersion, L" 3.4" ) )		return true;

		if ( StrIStr( szVersion, L" 6." ) )			return true;

		if ( StrIStr( szVersion, L" 7." ) )			return true;

		if ( StrIStr( szVersion, L" pro" ) )		return true;

		return false;

	}

	// LimeWire

	if ( StrIStr( sUserAgent.c_str(), L"LimeWire" ) )

	{

		return false;

	}

	// Dianlei: Shareaza rip-off

	// add only based on alpha code, need verification for others

	if ( const wchar_t* szVersion = StrIStr( sUserAgent.c_str(), L"Dianlei" ) )

	{

		szVersion += 7;

		if ( StrIStr( szVersion, L" 1." ) )			return true;

		if ( StrIStr( szVersion, L" 0." ) )			return true;

		return false;

	}

	// BearShare

	if ( const wchar_t* szVersion = StrIStr( sUserAgent.c_str(), L"BearShare" ) )

	{

		szVersion += 9;

		if ( StrIStr( szVersion, L" Lite" ) )		return true;

		if ( StrIStr( szVersion, L" Pro" ) )		return true;

		if ( StrIStr( szVersion, L" MP3" ) ) 		return true;	// GPL breaker

		if ( StrIStr( szVersion, L" Music" ) ) 		return true;	// GPL breaker

		if ( StrIStr( szVersion, L" 6." ) ) 		return true;	// iMesh

		return false;

	}

	// iMesh

	if ( StrIStr( sUserAgent.c_str(), L"iMesh" ) )						return true;

	// Identified Shareaza Leecher Mod

	if ( StrIStr( sUserAgent.c_str(), L"eMule mod (4)" ) )				return true;

	// Fildelarprogram

	if ( StrIStr( sUserAgent.c_str(), L"Fildelarprogram" ) )			return true;

	// Trilix

	if ( StrIStr( sUserAgent.c_str(), L"Trilix" ) )						return true;

	// Gnutella Turbo (Look into this client some more)

	if ( StrIStr( sUserAgent.c_str(), L"Gnutella Turbo" ) )				return true;

	// Mastermax File Sharing

	if ( StrIStr( sUserAgent.c_str(), L"Mastermax File Sharing" ) )		return true;

	// Fastload.TV

	if ( StrIStr( sUserAgent.c_str(), L"Fastload.TV" ) )				return true;

	// GPL breakers- Clients violating the GPL

	// See http://www.gnu.org/copyleft/gpl.html

	// Some other breakers outside the list

	if ( StrIStr( sUserAgent.c_str(), L"K-Lite" ) )						return true; // Is it bad?

	if ( StrIStr( sUserAgent.c_str(), L"SlingerX" ) )					return true; // Rip-off with bad tweaks

	if ( StrIStr( sUserAgent.c_str(), L"C -3.0.1" ) )					return true;

	if ( StrIStr( sUserAgent.c_str(), L"vagaa" ) )						return true; // Not clear why it's bad

	if ( StrIStr( sUserAgent.c_str(), L"mxie" ) )						return true; // Leechers, do not allow to connect

	if ( StrIStr( sUserAgent.c_str(), L"WinMX" ) )						return true;

	if ( StrIStr( sUserAgent.c_str(), L"eTomi" ) )						return true; // outdated rip-off

	// Unknown- Assume OK

	return false;

}

bool CSecurity::IsClientBanned(const std::wstring& sUserAgent)

{

	// No user agent- assume OK

	if ( sUserAgent.empty() )										return false;

	// i2hub - leecher client. (Tested, does not upload)

	if ( StrIStr( sUserAgent.c_str(), L"i2hub 2.0" ) )					return true;

	// foxy - leecher client. (Tested, does not upload)

	// having something like Authentication which is not defined on specification

	if ( StrIStr( sUserAgent.c_str(), L"foxy" ) )						return true;

	// Check by content filter

	// TODO: Implement user agent filter type

	return IsDenied( sUserAgent.c_str() );

}

bool CSecurity::IsAgentBlocked(const std::wstring& sUserAgent) const

{

	// The remote computer didn't send a "User-Agent", or it sent whitespace

	if ( sUserAgent.empty() )										return true;

	// Loop through the list of programs to block

	for ( string_set::const_iterator i = Settings.Uploads.BlockAgents.begin() ;

		i != Settings.Uploads.BlockAgents.end(); ++i )

	{

		if ( StrIStr( sUserAgent.c_str(), (*i).c_str() ) )							return true;

	}

	// Allow it

	return false;

}

bool CSecurity::IsVendorBlocked(const std::wstring& sVendor) const

{

	// foxy - leecher client. (Tested, does not upload)

	// having something like Authentication which is not defined on specification

	if ( StrIStr( sVendor.c_str(), L"foxy" ) )							return true;

	// Allow it

	return false;

}

//////////////////////////////////////////////////////////////////////

// CSecurity XML persistence (semantic .dat format)

static void SecureRuleToXML(const CSecureRule* pRule, tinyxml2::XMLElement* pParent)

{

	tinyxml2::XMLElement* pNode = (pParent)->InsertNewChildElement( "rule" );

	{ std::string strVal = Conv::Utf8( pRule->m_sComment ); if ( !strVal.empty() ) (pNode)->SetAttribute( "comment", strVal.c_str() ); };

	switch ( pRule->m_nType )

	{

	case CSecureRule::srAddress:

		{

			{ std::string strVal = Conv::Utf8( L"address" ); if ( !strVal.empty() ) (pNode)->SetAttribute( "type", strVal.c_str() ); };

			std::wstring strValue;

			strValue = std::format( L"{}.{}.{}.{}", 

				pRule->m_nIP[0],  pRule->m_nIP[1],  pRule->m_nIP[2],  pRule->m_nIP[3]  );

			{ std::string strVal = Conv::Utf8( strValue ); if ( !strVal.empty() ) (pNode)->SetAttribute( "address", strVal.c_str() ); };

			strValue = std::format( L"{}.{}.{}.{}", 

				pRule->m_nMask[0],  pRule->m_nMask[1],  pRule->m_nMask[2],  pRule->m_nMask[3]  );

			{ std::string strVal = Conv::Utf8( strValue ); if ( !strVal.empty() ) (pNode)->SetAttribute( "mask", strVal.c_str() ); };

			break;

		}

	case CSecureRule::srAddressIPv6:

		{

			{ std::string strVal = Conv::Utf8( L"ipv6address" ); if ( !strVal.empty() ) (pNode)->SetAttribute( "type", strVal.c_str() ); };

			{ std::string strVal = Conv::Utf8( IPv6ToString( &pRule->m_nIPv6, false ) ); if ( !strVal.empty() ) (pNode)->SetAttribute( "address", strVal.c_str() ); }

			(pNode)->SetAttribute( "prefixLength", (uint32_t)pRule->m_nIPv6PrefixLen );

			break;

		}

	case CSecureRule::srContentAny:

	case CSecureRule::srContentAll:

	case CSecureRule::srContentRegExp:

		{

			{ std::string strVal = Conv::Utf8( L"content" ); if ( !strVal.empty() ) (pNode)->SetAttribute( "type", strVal.c_str() ); };

			const wchar_t* pszMatch = L"any";

			if ( pRule->m_nType == CSecureRule::srContentAll )

				pszMatch = L"all";

			else if ( pRule->m_nType == CSecureRule::srContentRegExp )

				pszMatch = L"regexp";

			{ std::string strVal = Conv::Utf8( pszMatch ); if ( !strVal.empty() ) (pNode)->SetAttribute( "match", strVal.c_str() ); };

			{ std::string strVal = Conv::Utf8( pRule->GetContentWords() ); if ( !strVal.empty() ) (pNode)->SetAttribute( "content", strVal.c_str() ); };

			break;

		}

	}

	const wchar_t* pszAction = L"null";

	if ( pRule->m_nAction == CSecureRule::srAccept )

		pszAction = L"accept";

	else if ( pRule->m_nAction == CSecureRule::srDeny )

		pszAction = L"deny";

	{ std::string strVal = Conv::Utf8( pszAction ); if ( !strVal.empty() ) (pNode)->SetAttribute( "action", strVal.c_str() ); };

	(pNode)->SetAttribute( "expire", (uint32_t)pRule->m_nExpire );

	(pNode)->SetAttribute( "ever", (uint32_t)pRule->m_nEver );

	{ std::string strVal = Conv::Utf8( Hashes::toGuid( &pRule->m_pGUID[ 0 ] ) ); if ( !strVal.empty() ) (pNode)->SetAttribute( "guid", strVal.c_str() ); };

}

static bool SecureRuleFromXML(const tinyxml2::XMLElement* pNode, CSecureRule* pRule)

{

	pRule->m_sComment = Conv::Wide( (pNode)->Attribute( "comment" ) );

	std::wstring strType = Conv::Wide( (pNode)->Attribute( "type" ) );

	if ( RazaStrICmp( strType.c_str(), L"address" ) == 0 )

	{

		pRule->m_nType = CSecureRule::srAddress;

		uint32_t x[4];

		if ( std::swscanf( Conv::Wide( (pNode)->Attribute( "address" ) ).c_str(), L"%u.%u.%u.%u",

			&x[0], &x[1], &x[2], &x[3] ) == 4 )

		{

			pRule->m_nIP[0] = (uint8_t)x[0]; pRule->m_nIP[1] = (uint8_t)x[1];

			pRule->m_nIP[2] = (uint8_t)x[2]; pRule->m_nIP[3] = (uint8_t)x[3];

		}

		if ( std::swscanf( Conv::Wide( (pNode)->Attribute( "mask" ) ).c_str(), L"%u.%u.%u.%u",

			&x[0], &x[1], &x[2], &x[3] ) == 4 )

		{

			pRule->m_nMask[0] = (uint8_t)x[0]; pRule->m_nMask[1] = (uint8_t)x[1];

			pRule->m_nMask[2] = (uint8_t)x[2]; pRule->m_nMask[3] = (uint8_t)x[3];

		}

		else

		{

			memset( pRule->m_nMask, 0xFF, sizeof( pRule->m_nMask ) );

		}

	}

	else if ( RazaStrICmp( strType.c_str(), L"ipv6address" ) == 0 )

	{

		pRule->m_nType = CSecureRule::srAddressIPv6;

		pRule->m_nIPv6 = in6_addr();

		IPv6FromString( Conv::Wide( (pNode)->Attribute( "address" ) ), &pRule->m_nIPv6 );

		pRule->m_nIPv6PrefixLen = (uint8_t)(uint32_t)(pNode)->UnsignedAttribute( "prefixLength", 128 );

	}

	else if ( RazaStrICmp( strType.c_str(), L"content" ) == 0 )

	{

		pRule->m_nType = CSecureRule::srContentAny;

		std::wstring strMatch = Conv::Wide( (pNode)->Attribute( "match" ) );

		if ( RazaStrICmp( strMatch.c_str(), L"all" ) == 0 )

			pRule->m_nType = CSecureRule::srContentAll;

		else if ( RazaStrICmp( strMatch.c_str(), L"regexp" ) == 0 )

			pRule->m_nType = CSecureRule::srContentRegExp;

		pRule->SetContentWords( Conv::Wide( (pNode)->Attribute( "content" ) ) );

		if ( pRule->m_pContent == nullptr )

			return false;

	}

	else

	{

		return false;

	}

	std::wstring strAction = Conv::Wide( (pNode)->Attribute( "action" ) );

	if ( RazaStrICmp( strAction.c_str(), L"null" ) == 0 )

		pRule->m_nAction = CSecureRule::srNull;

	else if ( RazaStrICmp( strAction.c_str(), L"accept" ) == 0 )

		pRule->m_nAction = CSecureRule::srAccept;

	else if ( RazaStrICmp( strAction.c_str(), L"deny" ) == 0 || strAction.empty() )

		pRule->m_nAction = CSecureRule::srDeny;

	else

		return false;

	pRule->m_nExpire = (uint32_t)(pNode)->UnsignedAttribute( "expire" );

	pRule->m_nEver = (uint32_t)(pNode)->UnsignedAttribute( "ever" );

	if ( ! Hashes::fromGuid( &pRule->m_pGUID[ 0 ], Conv::Wide( (pNode)->Attribute( "guid" ) ).c_str() ) )

		ShareazaCreateGuid( &pRule->m_pGUID[ 0 ] );

	pRule->MaskFix();

	return true;

}

void CSecurity::ToXML(tinyxml2::XMLElement* pNode)

{

	(pNode)->SetAttribute( "denyPolicy", m_bDenyPolicy != false );

	for ( CSecureRule* pRule : m_pRules )

		SecureRuleToXML( pRule, pNode );

	for ( CAddressRuleMap::const_iterator i = m_pIPRules.begin() ; i != m_pIPRules.end() ; ++i )

		SecureRuleToXML( ( *i ).second, pNode );

	for ( CAddressIPv6RuleMap::const_iterator i = m_pIPv6Rules.begin() ; i != m_pIPv6Rules.end() ; ++i )

		SecureRuleToXML( ( *i ).second, pNode );

}

bool CSecurity::FromXML(const tinyxml2::XMLElement* pNode)

{

	if ( pNode == nullptr || strcmp( pNode->Name(), "security" ) != 0 )

		return false;

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	Clear();

	m_bDenyPolicy = (pNode)->BoolAttribute( "denyPolicy", false ) ? true : false;

	uint32_t nNow = static_cast< uint32_t >( time( nullptr ) );

	for ( const tinyxml2::XMLElement* pRuleElem = pNode->FirstChildElement( "rule" ) ;

		pRuleElem != nullptr ; pRuleElem = pRuleElem->NextSiblingElement( "rule" ) )

	{

		CSecureRule* pRule = new CSecureRule( false );

		if ( ! SecureRuleFromXML( pRuleElem, pRule ) )

		{

			delete pRule;

			continue;

		}

		if ( ! pRule->IsExpired( nNow, true ) )

		{

			// special treatment for single IP security rules

			if ( pRule->m_nType == CSecureRule::srAddress &&

				*(uint32_t*)pRule->m_nMask == 0xffffffff )

			{

				m_pIPRules[ *(uint32_t*)pRule->m_nIP ] = pRule;

			}

			else if ( pRule->m_nType == CSecureRule::srAddressIPv6 &&

				pRule->m_nIPv6PrefixLen == 128 )

			{

				m_pIPv6Rules[ pRule->m_nIPv6 ] = pRule;

			}

			else

			{

				m_pRules.push_back( pRule );

			}

			pRule = nullptr;	// Ownership transferred to the rule tables

		}

		else

			delete pRule;

	}

	return true;

}

