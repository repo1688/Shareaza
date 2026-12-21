#include "StdAfx.h"
#include "Shareaza.h"
#include "Buffer.h"
#include "LiveList.h"
#include "Settings.h"
#include "Security.h"
#include "ShareazaFile.h"
#include "QuerySearch.h"
#include "XML.h"
#include <tinyxml2.h>
#include "ValueConv.h"

CSecurity Security;
CAdultFilter AdultFilter;


//////////////////////////////////////////////////////////////////////
// CSecurity construction

CSecurity::CSecurity()
{
	m_bDenyPolicy = FALSE;
}

CSecurity::~CSecurity()
{
	Clear();
}

//////////////////////////////////////////////////////////////////////
// CSecurity rule access

POSITION CSecurity::GetIterator() const
{
	return m_pRules.GetHeadPosition();
}

CSecureRule* CSecurity::GetNext(POSITION& pos) const
{
	return m_pRules.GetNext( pos );
}

INT_PTR CSecurity::GetCount() const
{
	return m_pRules.size() + m_pIPRules.size();
}

BOOL CSecurity::Check(CSecureRule* pRule) const
{
	CQuickLock oLock( m_pSection );

	return pRule != NULL && GetGUID( pRule->m_pGUID ) != NULL;
}

CSecureRule* CSecurity::GetGUID(const GUID& pGUID) const
{
	CQuickLock oLock( m_pSection );

	for ( POSITION pos = m_pRules.GetHeadPosition() ; pos ; )
	{
		CSecureRule* pRule = m_pRules.GetNext( pos );
		if ( pRule->m_pGUID == pGUID ) return pRule;
	}

	for ( CAddressRuleMap::const_iterator i = m_pIPRules.begin(); i != m_pIPRules.end(); ++i )
	{
		if( (*i).second->m_pGUID == pGUID ) return (*i).second;
	}

	return NULL;
}

//////////////////////////////////////////////////////////////////////
// CSecurity rule modification

void CSecurity::Add(CSecureRule* pRule)
{
	{
		CQuickLock oLock( m_pSection );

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
			if ( pExistingRule == NULL )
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
	PostMainWndMessage( WM_SANITY_CHECK );
}

void CSecurity::Remove(CSecureRule* pRule)
{
	CQuickLock oLock( m_pSection );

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

void CSecurity::MoveUp(CSecureRule* pRule)
{
	CQuickLock oLock( m_pSection );

	auto itMe = std::find( m_pRules.begin(), m_pRules.end(), pRule );
	if ( itMe == m_pRules.end() ) return;

	if ( itMe != m_pRules.begin() )
	{
		auto itOther = std::prev( itMe );
		m_pRules.insert( itOther, pRule );
		m_pRules.erase( itMe );
	}
}

void CSecurity::MoveDown(CSecureRule* pRule)
{
	CQuickLock oLock( m_pSection );

	auto itMe = std::find( m_pRules.begin(), m_pRules.end(), pRule );
	if ( itMe == m_pRules.end() ) return;

	auto itOther = itMe;
	++itOther;

	if ( itOther != m_pRules.end() )
	{
		m_pRules.insert( std::next( itOther ), pRule );
		m_pRules.erase( itMe );
	}
}

void CSecurity::Clear()
{
	CQuickLock oLock( m_pSection );

	// Phase 3: CMap POSITION 遍历 → unordered_map iterator
	for ( auto& [key, pComplain] : m_Complains )
	{
		delete pComplain;
	}
	m_Complains.clear();

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		delete GetNext( pos );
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

void CSecurity::Ban(const CShareazaFile* pFile, int32_t nBanLength, BOOL bMessage, const wchar_t* szComment)
{
	CQuickLock oLock( m_pSection );

	uint32_t tNow = static_cast< uint32_t >( time( NULL ) );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		POSITION posLast = pos;
		CSecureRule* pRule = GetNext( pos );

		if ( pRule->IsExpired( tNow ) )
		{
			m_pRules.RemoveAt( posLast );
			delete pRule;
		}
		else if ( pRule->Match( pFile ) )
		{
			if ( pRule->m_nAction == CSecureRule::srDeny )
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
	}

	CSecureRule* pRule = new CSecureRule();
	pRule->m_nAction = CSecureRule::srDeny;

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

	if ( bMessage && pFile )
		wprintf( L"Added a security rule to block %s.\n", pFile->m_sName.c_str() );
}

void CSecurity::Ban(const IN_ADDR* pAddress, int32_t nBanLength, BOOL bMessage, const wchar_t* szComment)
{
	CQuickLock oLock( m_pSection );

	uint32_t tNow = static_cast< uint32_t >( time( NULL ) );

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

	switch ( nBanLength )
	{
	case banSession:
		pIPRule->m_nExpire	= CSecureRule::srSession;
		pIPRule->m_sComment	= L"Session Ban";
		break;
	case ban5Mins:
		pIPRule->m_nExpire	= tNow + 300;
		pIPRule->m_sComment	= L"Temp Ignore";
		break;
	case ban30Mins:
		pIPRule->m_nExpire	= tNow + 1800;
		pIPRule->m_sComment	= L"Temp Ignore";
		break;
	case ban2Hours:
		pIPRule->m_nExpire	= tNow + 7200;
		pIPRule->m_sComment	= L"Temp Ignore";
		break;
	case banWeek:
		pIPRule->m_nExpire	= tNow + 604800;
		pIPRule->m_sComment	= L"Client Block";
		break;
	case banForever:
		pIPRule->m_nExpire	= CSecureRule::srIndefinite;
		pIPRule->m_sComment	= L"Ban";
		break;
	default:
		pIPRule->m_nExpire	= CSecureRule::srSession;
		pIPRule->m_sComment	= L"Session Ban";
	}

	if ( szComment )
		pIPRule->m_sComment = szComment;

	CopyMemory( pIPRule->m_nIP, pAddress, sizeof pIPRule->m_nIP );

	Add( pIPRule );

	if ( bMessage )
	{
		wprintf( L"Added a security rule to block %s.\n", WideFromAscii( inet_ntoa( *pAddress  ) ).c_str() );
	}
}

void CSecurity::Ban(const IN6_ADDR* pAddress, int32_t nBanLength, BOOL bMessage, const wchar_t* szComment)
{
	CQuickLock oLock( m_pSection );

	uint32_t tNow = static_cast< uint32_t >( time( NULL ) );
	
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

	switch ( nBanLength )
	{
	case banSession:
		pIPRule->m_nExpire	= CSecureRule::srSession;
		pIPRule->m_sComment	= L"Session Ban";
		break;
	case ban5Mins:
		pIPRule->m_nExpire	= tNow + 300;
		pIPRule->m_sComment	= L"Temp Ignore";
		break;
	case ban30Mins:
		pIPRule->m_nExpire	= tNow + 1800;
		pIPRule->m_sComment	= L"Temp Ignore";
		break;
	case ban2Hours:
		pIPRule->m_nExpire	= tNow + 7200;
		pIPRule->m_sComment	= L"Temp Ignore";
		break;
	case banWeek:
		pIPRule->m_nExpire	= tNow + 604800;
		pIPRule->m_sComment	= L"Client Block";
		break;
	case banForever:
		pIPRule->m_nExpire	= CSecureRule::srIndefinite;
		pIPRule->m_sComment	= L"Ban";
		break;
	default:
		pIPRule->m_nExpire	= CSecureRule::srSession;
		pIPRule->m_sComment	= L"Session Ban";
	}

	if ( szComment )
		pIPRule->m_sComment = szComment;

	pIPRule->m_nIPv6 = *pAddress;

	Add( pIPRule );

	if ( bMessage )
	{
		wprintf( L"Added a security rule to block %s.\n", IPv6ToString( pAddress ).c_str() );
	}
}


//////////////////////////////////////////////////////////////////////
// CSecurity complain

bool CSecurity::Complain(const IN_ADDR* pAddress, int32_t nBanLength, int32_t nExpire, int32_t nCount)
{
	CQuickLock oLock( m_pSection );

	uint32_t nNow = static_cast< uint32_t >( time( NULL ) );

	CComplain* pComplain = NULL;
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

BOOL CSecurity::IsDenied(const IN_ADDR* pAddress)
{
	CQuickLock oLock( m_pSection );

	uint32_t nNow = static_cast< uint32_t >( time( NULL ) );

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
				return FALSE;
			else if ( pIPRule->m_nAction == CSecureRule::srDeny )
				return TRUE;
		}
	}

	// Second, check the miss cache if the IP has already been checked and found to be OK.
	// if the address is in cache, it is a miss and no lookup is needed
	if ( m_Cache.count( *(uint32_t*) pAddress ) )
		return m_bDenyPolicy;

	// Third, check whether the IP is still stored in one of the old rules or the IP range blocking rules.
	for ( POSITION pos = GetIterator() ; pos ; )
	{
		POSITION posLast = pos;
		CSecureRule* pRule = GetNext( pos );

		if ( pRule->IsExpired( nNow ) )
		{
			m_pRules.RemoveAt( posLast );
			delete pRule;
		}
		else if ( pRule->Match( pAddress ) )
		{
			pRule->m_nToday ++;
			pRule->m_nEver ++;

			if ( pRule->m_nExpire > CSecureRule::srSession && pRule->m_nExpire < nNow + 300 )
				// Add 5 min penalty for early access
				pRule->m_nExpire = nNow + 300;

			if ( pRule->m_nAction == CSecureRule::srAccept )
				return FALSE;
			else if ( pRule->m_nAction == CSecureRule::srDeny )
				return TRUE;
		}
	}

	// If the IP is clean, add it to the miss cache
	m_Cache.insert( *(uint32_t*) pAddress );

	// In this case, return our default policy
	return m_bDenyPolicy;
}

BOOL CSecurity::IsDenied(const IN6_ADDR* pAddress)
{
	CQuickLock oLock( m_pSection );

	uint32_t nNow = static_cast< uint32_t >( time( NULL ) );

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
				return FALSE;
			else if ( pIPRule->m_nAction == CSecureRule::srDeny )
				return TRUE;
		}
	}

	
	// Second, check the miss cache if the IP has already been checked and found to be OK.
	// if the address is in cache, it is a miss and no lookup is needed
	if ( m_CacheIPv6.count( *pAddress ) )
		return m_bDenyPolicy;

	// Third, check whether the IP is still stored in one of the old rules or the IP range blocking rules.
	for ( POSITION pos = GetIterator() ; pos ; )
	{
		POSITION posLast = pos;
		CSecureRule* pRule = GetNext( pos );

		if ( pRule->IsExpired( nNow ) )
		{
			m_pRules.RemoveAt( posLast );
			delete pRule;
		}
		else if ( pRule->Match( pAddress ) )
		{
			pRule->m_nToday ++;
			pRule->m_nEver ++;

			if ( pRule->m_nExpire > CSecureRule::srSession && pRule->m_nExpire < nNow + 300 )
				// Add 5 min penalty for early access
				pRule->m_nExpire = nNow + 300;

			if ( pRule->m_nAction == CSecureRule::srAccept )
				return FALSE;
			else if ( pRule->m_nAction == CSecureRule::srDeny )
				return TRUE;
		}
	}

	// If the IP is clean, add it to the miss cache
	m_CacheIPv6.insert( *pAddress );

	return FALSE;
}

BOOL CSecurity::IsDenied(const wchar_t* pszContent)
{
	CQuickLock oLock( m_pSection );

	uint32_t tNow = static_cast< uint32_t >( time( NULL ) );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		POSITION posLast = pos;
		CSecureRule* pRule = GetNext( pos );

		if ( pRule->IsExpired( tNow ) )
		{
			m_pRules.RemoveAt( posLast );
			delete pRule;
		}
		else if ( pRule->Match( pszContent ) )
		{
			pRule->m_nToday ++;
			pRule->m_nEver ++;

			if ( pRule->m_nExpire > CSecureRule::srSession &&
				pRule->m_nExpire < tNow + 300 )
				// Add 5 min penalty for early access
				pRule->m_nExpire = tNow + 300;

			if ( pRule->m_nAction == CSecureRule::srAccept )
				return FALSE;
			else if ( pRule->m_nAction == CSecureRule::srDeny )
				return TRUE;
		}
	}

	return m_bDenyPolicy;
}

//////////////////////////////////////////////////////////////////////
// CSecurity check file size, hash

BOOL CSecurity::IsDenied(const CShareazaFile* pFile)
{
	CQuickLock oLock( m_pSection );

	uint32_t tNow = static_cast< uint32_t >( time( NULL ) );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		POSITION posLast = pos;
		CSecureRule* pRule = GetNext( pos );

		if ( pRule->IsExpired( tNow ) )
		{
			m_pRules.RemoveAt( posLast );
			delete pRule;
		}
		else if ( pRule->Match( pFile ) )
		{
			pRule->m_nToday ++;
			pRule->m_nEver ++;

			if ( pRule->m_nExpire > CSecureRule::srSession &&
				pRule->m_nExpire < tNow + 300 )
				// Add 5 min penalty for early access
				pRule->m_nExpire = tNow + 300;

			if ( pRule->m_nAction == CSecureRule::srAccept )
				return FALSE;
			else if ( pRule->m_nAction == CSecureRule::srDeny )
				return TRUE;
		}
	}

	return m_bDenyPolicy;
}

BOOL CSecurity::IsDenied(const CQuerySearch* pQuery, const std::wstring& strContent)
{
	CQuickLock oLock( m_pSection );

	uint32_t tNow = static_cast< uint32_t >( time( NULL ) );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		POSITION posLast = pos;
		CSecureRule* pRule = GetNext( pos );

		if ( pRule->IsExpired( tNow ) )
		{
			m_pRules.RemoveAt( posLast );
			delete pRule;
		}
		else if ( pRule->Match( pQuery, strContent ) )
		{
			pRule->m_nToday ++;
			pRule->m_nEver ++;

			if ( pRule->m_nAction == CSecureRule::srAccept )
				return FALSE;
			else if ( pRule->m_nAction == CSecureRule::srDeny )
				return TRUE;
		}
	}

	return m_bDenyPolicy;
}

//////////////////////////////////////////////////////////////////////
// CSecurity expire

void CSecurity::Expire()
{
	CQuickLock oLock( m_pSection );

	uint32_t nNow = static_cast< uint32_t >( time( NULL ) );

	// Phase 3: CMap POSITION 遍历 → unordered_map iterator
	// 注意：遍历中 erase 会使当前 iterator 失效，必须手动保存 next
	for ( auto it = m_Complains.begin() ; it != m_Complains.end() ; )
	{
		auto pComplain = it->second;
		if ( pComplain->m_nExpire < nNow )
		{
			auto itNext = std::next( it );
			m_Complains.erase( it );
			delete pComplain;
			it = itNext;
		}
		else
		{
			++it;
		}
	}

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		POSITION posLast = pos;
		CSecureRule* pRule = GetNext( pos );

		if ( pRule->IsExpired( nNow ) )
		{
			m_pRules.RemoveAt( posLast );
			delete pRule;
		}
	}

	for ( CAddressRuleMap::const_iterator i = m_pIPRules.begin(); i != m_pIPRules.end(); )
	{
		if ( (*i).second->IsExpired( nNow ) )
		{
			i = m_pIPRules.erase( i );
		}
		else
		{
			++i;
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CSecurity load and save

BOOL CSecurity::Load()
{
	std::wstring strFile = Settings.General.UserPath + L"\\Data\\Security.dat";

	// New format: semantic XML document
	if ( PathFileExists( strFile.c_str() ) )
	{
		tinyxml2::XMLDocument* pDoc = ( [&]() -> tinyxml2::XMLDocument* { tinyxml2::XMLDocument* pXmlDoc = new tinyxml2::XMLDocument(); if ( pXmlDoc->LoadFile( Conv::Utf8( strFile ).c_str() ) != tinyxml2::XML_SUCCESS || pXmlDoc->RootElement() == NULL ) { delete pXmlDoc; return NULL; } return pXmlDoc; }() );
		if ( pDoc != NULL )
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

			if ( ! bLoaded )
				wprintf( L"Failed to load security rules: %s\n", strFile.c_str() );

			return bLoaded ? TRUE : FALSE;
		}
	}

	// Not valid XML
	wprintf( L"Failed to load security rules: %s\n", strFile.c_str() );
	return FALSE;
}

BOOL CSecurity::Save()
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
		CQuickLock oLock( m_pSection );
		ToXML( pRoot );
	}
	catch ( const CRazaException& )
	{
		DeleteFile( strTemp.c_str() );
		wprintf( L"Failed to save security rules: %s\n", strTemp.c_str() );
		return FALSE;
	}

	if ( ! ( [&]() -> bool { tinyxml2::XMLPrinter oPrinter( NULL, false, 0 ); oDoc.Print( &oPrinter ); size_t nXmlSize = oPrinter.CStrSize(); if ( nXmlSize > 0 && oPrinter.CStr()[ nXmlSize - 1 ] == 0 ) nXmlSize--; CRazaFile pXmlFile; if ( ! pXmlFile.Open( strTemp.c_str(), CRazaFile::modeWrite | CRazaFile::modeCreate | CRazaFile::osWriteThrough ) ) return false; try { if ( nXmlSize ) pXmlFile.Write( oPrinter.CStr(), (UINT)nXmlSize ); pXmlFile.Close(); } catch ( const CRazaException& ) { pXmlFile.Abort(); return false; } return true; }() ) )
	{
		DeleteFile( strTemp.c_str() );
		wprintf( L"Failed to save security rules: %s\n", strTemp.c_str() );
		return FALSE;
	}

	if ( ! MoveFileEx( strTemp.c_str(), strFile.c_str(), MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING ) )
	{
		DeleteFile( strTemp.c_str() );
		wprintf( L"Failed to save security rules: %s\n", strFile.c_str() );
		return FALSE;
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CSecurity XML

const wchar_t* CSecurity::xmlns = L"http://www.shareaza.com/schemas/Security.xsd";

CXMLElement* CSecurity::ToXML(BOOL bRules)
{
	CXMLElement* pXML = new CXMLElement( NULL, L"security" );
	pXML->AddAttribute( L"xmlns", CSecurity::xmlns );

	if ( bRules )
	{
		for ( POSITION pos = GetIterator() ; pos ; )
		{
			pXML->AddElement( GetNext( pos )->ToXML() );
		}

		for ( CAddressRuleMap::const_iterator i = m_pIPRules.begin(); i != m_pIPRules.end(); ++i )
		{
			pXML->AddElement( (*i).second->ToXML() );
		}
	}

	return pXML;
}

BOOL CSecurity::FromXML(CXMLElement* pXML)
{
	if ( ! pXML->IsNamed( L"security" ) ) return FALSE;

	int32_t nCount = 0;

	for ( POSITION pos = pXML->GetElementIterator() ; pos ; )
	{
		CXMLElement* pElement = pXML->GetNextElement( pos );

		if ( pElement->IsNamed( L"rule" ) )
		{
			CQuickLock oLock( m_pSection );
			CSecureRule* pRule	= NULL;
			std::wstring strGUID		= pElement->GetAttributeValue( L"guid" );
			BOOL bExisting		= FALSE;
			GUID pGUID;

			if ( Hashes::fromGuid( strGUID.c_str(), &pGUID ) )
			{
				if ( ( pRule = GetGUID( pGUID ) ) != NULL ) bExisting = TRUE;

				if ( pRule == NULL )
				{
					pRule = new CSecureRule( FALSE );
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

BOOL CSecurity::Import(const wchar_t* pszFile)
{
	CBuffer pBuffer;
	CRazaFile pFile;

	if ( ! pFile.Open( pszFile, CRazaFile::modeRead ) ) return FALSE;
	pBuffer.EnsureBuffer( (uint32_t)pFile.GetLength() );
	pBuffer.m_nLength = (uint32_t)pFile.GetLength();
	pFile.Read( pBuffer.m_pBuffer, pBuffer.m_nLength );
	pFile.Close();

	CXMLElement* pXML = CXMLElement::FromBytes( pBuffer.m_pBuffer, pBuffer.m_nLength, TRUE );
	BOOL bResult = FALSE;

	if ( pXML != NULL )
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
				CQuickLock oLock( m_pSection );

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

				bResult = TRUE;
			}
			else
			{
				delete pRule;
			}
		}
	}

	// Check all lists for newly denied hosts
	PostMainWndMessage( WM_SANITY_CHECK );

	return bResult;
}

BOOL CSecurity::IsClientBad(const std::wstring& sUserAgent) const
{
	// No user agent- assume bad
	if ( sUserAgent.empty() )							return TRUE; // They allowed to connect but no searches were performed

	// Bad/unapproved versions of Shareaza
	// Really obsolete versions of Shareaza should be blocked. (they may have bad settings)
	if ( const wchar_t* szVersion = _tcsistr( sUserAgent.c_str(), L"shareaza" ) )
	{
		szVersion += 8;
		if ( _tcsistr( szVersion, L" 0." ) )			return TRUE;
		if ( _tcsistr( szVersion, L" 1." ) )			return TRUE;	// There can be some 1.x versions of the real Shareaza but most are fakes
		if ( _tcsistr( szVersion, L" 2.0" ) )		return TRUE;	// There is also a Shareaza rip-off that identify as Shareaza 2.0.0.0 (The real Shareaza 2.0.0.0 is so old and bad)
		if ( _tcsistr( szVersion, L" 3.0" ) )		return TRUE;
		if ( _tcsistr( szVersion, L" 3.1" ) )		return TRUE;
		if ( _tcsistr( szVersion, L" 3.2" ) )		return TRUE;
		if ( _tcsistr( szVersion, L" 3.3" ) )		return TRUE;
		if ( _tcsistr( szVersion, L" 3.4" ) )		return TRUE;
		if ( _tcsistr( szVersion, L" 6." ) )			return TRUE;
		if ( _tcsistr( szVersion, L" 7." ) )			return TRUE;
		if ( _tcsistr( szVersion, L" pro" ) )		return TRUE;
		return FALSE;
	}

	// LimeWire
	if ( const wchar_t* szVersion = _tcsistr( sUserAgent.c_str(), L"LimeWire" ) )
	{
		szVersion += 8;
		return FALSE;
	}

	// Dianlei: Shareaza rip-off
	// add only based on alpha code, need verification for others
	if ( const wchar_t* szVersion = _tcsistr( sUserAgent.c_str(), L"Dianlei" ) )
	{
		szVersion += 7;
		if ( _tcsistr( szVersion, L" 1." ) )			return TRUE;
		if ( _tcsistr( szVersion, L" 0." ) )			return TRUE;
		return FALSE;
	}

	// BearShare
	if ( const wchar_t* szVersion = _tcsistr( sUserAgent.c_str(), L"BearShare" ) )
	{
		szVersion += 9;
		if ( _tcsistr( szVersion, L" Lite" ) )		return TRUE;
		if ( _tcsistr( szVersion, L" Pro" ) )		return TRUE;
		if ( _tcsistr( szVersion, L" MP3" ) ) 		return TRUE;	// GPL breaker
		if ( _tcsistr( szVersion, L" Music" ) ) 		return TRUE;	// GPL breaker
		if ( _tcsistr( szVersion, L" 6." ) ) 		return TRUE;	// iMesh
		return FALSE;
	}

	// iMesh
	if ( _tcsistr( sUserAgent.c_str(), L"iMesh" ) )						return TRUE;

	// Identified Shareaza Leecher Mod
	if ( _tcsistr( sUserAgent.c_str(), L"eMule mod (4)" ) )				return TRUE;

	// Fildelarprogram
	if ( _tcsistr( sUserAgent.c_str(), L"Fildelarprogram" ) )			return TRUE;

	// Trilix
	if ( _tcsistr( sUserAgent.c_str(), L"Trilix" ) )						return TRUE;

	// Gnutella Turbo (Look into this client some more)
	if ( _tcsistr( sUserAgent.c_str(), L"Gnutella Turbo" ) )				return TRUE;

	// Mastermax File Sharing
	if ( _tcsistr( sUserAgent.c_str(), L"Mastermax File Sharing" ) )		return TRUE;

	// Fastload.TV
	if ( _tcsistr( sUserAgent.c_str(), L"Fastload.TV" ) )				return TRUE;

	// GPL breakers- Clients violating the GPL
	// See http://www.gnu.org/copyleft/gpl.html
	// Some other breakers outside the list

	if ( _tcsistr( sUserAgent.c_str(), L"K-Lite" ) )						return TRUE; // Is it bad?

	if ( _tcsistr( sUserAgent.c_str(), L"SlingerX" ) )					return TRUE; // Rip-off with bad tweaks

	if ( _tcsistr( sUserAgent.c_str(), L"C -3.0.1" ) )					return TRUE;

	if ( _tcsistr( sUserAgent.c_str(), L"vagaa" ) )						return TRUE; // Not clear why it's bad

	if ( _tcsistr( sUserAgent.c_str(), L"mxie" ) )						return TRUE; // Leechers, do not allow to connect

	if ( _tcsistr( sUserAgent.c_str(), L"WinMX" ) )						return TRUE;

	if ( _tcsistr( sUserAgent.c_str(), L"eTomi" ) )						return TRUE; // outdated rip-off

	// Unknown- Assume OK
	return FALSE;
}

BOOL CSecurity::IsClientBanned(const std::wstring& sUserAgent)
{
	// No user agent- assume OK
	if ( sUserAgent.empty() )										return FALSE;

	// i2hub - leecher client. (Tested, does not upload)
	if ( _tcsistr( sUserAgent.c_str(), L"i2hub 2.0" ) )					return TRUE;

	// foxy - leecher client. (Tested, does not upload)
	// having something like Authentication which is not defined on specification
	if ( _tcsistr( sUserAgent.c_str(), L"foxy" ) )						return TRUE;

	// Check by content filter
	// TODO: Implement user agent filter type
	return IsDenied( sUserAgent.c_str() );
}

BOOL CSecurity::IsAgentBlocked(const std::wstring& sUserAgent) const
{
	// The remote computer didn't send a "User-Agent", or it sent whitespace
	if ( sUserAgent.empty() )										return TRUE;

	// Loop through the list of programs to block
	for ( string_set::const_iterator i = Settings.Uploads.BlockAgents.begin() ;
		i != Settings.Uploads.BlockAgents.end(); ++i )
	{
		if ( _tcsistr( sUserAgent.c_str(), (*i).c_str() ) )							return TRUE;
	}

	// Allow it
	return FALSE;
}

BOOL CSecurity::IsVendorBlocked(const std::wstring& sVendor) const
{
	// foxy - leecher client. (Tested, does not upload)
	// having something like Authentication which is not defined on specification
	if ( _tcsistr( sVendor.c_str(), L"foxy" ) )							return TRUE;

	// Allow it
	return FALSE;
}

CLiveList* CSecurity::GetList() const
{
	CQuickLock oLock( m_pSection );

	CLiveList* pLiveList = new CLiveList( 6, (UINT)GetCount() + (UINT)GetCount() / 4u );

	if ( CLiveItem* pDefault = pLiveList->Add( (LPVOID)0 ) )
	{
		pDefault->Set( 0, L"Default Policy" );
		pDefault->Set( 1, m_bDenyPolicy ? L"Deny" : L"Accept" );
		pDefault->Set( 3, L"X" );
		pDefault->SetImage( 0, m_bDenyPolicy ? 2 : 1 );
	}

	uint32_t tNow = static_cast< uint32_t >( time( NULL ) );

	int32_t nCount = 1;
	for ( POSITION pos = GetIterator() ; pos ; ++nCount )
	{
		GetNext( pos )->ToList( pLiveList, nCount, tNow );
	}

	for ( CAddressRuleMap::const_iterator i = m_pIPRules.begin(); i != m_pIPRules.end(); ++i, ++nCount )
	{
		(*i).second->ToList( pLiveList, nCount, tNow );
	}

	for ( CAddressIPv6RuleMap::const_iterator i = m_pIPv6Rules.begin(); i != m_pIPv6Rules.end(); ++i, ++nCount )
	{
		(*i).second->ToList( pLiveList, nCount, tNow );
	}

	return pLiveList;
}

//////////////////////////////////////////////////////////////////////
// CAdultFilter construction

CAdultFilter::CAdultFilter()
:	m_pszBlockedWords(NULL),
	m_pszDubiousWords(NULL),
	m_pszChildWords(NULL)
{
}

CAdultFilter::~CAdultFilter()
{
	if ( m_pszBlockedWords ) delete [] m_pszBlockedWords;
	m_pszBlockedWords = NULL;

	if ( m_pszDubiousWords ) delete [] m_pszDubiousWords;
	m_pszDubiousWords = NULL;

	if ( m_pszChildWords ) delete [] m_pszChildWords;
	m_pszChildWords = NULL;
}

void CAdultFilter::Load()
{
	CRazaFile pFile;
	std::wstring strFile = Settings.General.Path + L"\\Data\\AdultFilter.dat";
	std::wstring strBlockedWords, strDubiousWords, strChildWords;

	// Delete current adult filters (if present)
	if ( m_pszBlockedWords ) delete [] m_pszBlockedWords;
	m_pszBlockedWords = NULL;

	if ( m_pszDubiousWords ) delete [] m_pszDubiousWords;
	m_pszDubiousWords = NULL;

	if ( m_pszChildWords ) delete [] m_pszChildWords;
	m_pszChildWords = NULL;

	bool bXmlLoaded = false;

	// New format: semantic XML document
	if ( PathFileExists( strFile.c_str() ) )
	{
		tinyxml2::XMLDocument oDoc;
		if ( oDoc.LoadFile( Conv::Utf8( strFile ).c_str() ) == tinyxml2::XML_SUCCESS )
		{
			const tinyxml2::XMLElement* pRoot = oDoc.RootElement();
			if ( pRoot != NULL && _stricmp( pRoot->Name(), "adultFilter" ) == 0 )
			{
				if ( const tinyxml2::XMLElement* pElem = pRoot->FirstChildElement( "blocked" ) )
					if ( const char* pszText = pElem->GetText() ) strBlockedWords = Conv::Wide( pszText );
				if ( const tinyxml2::XMLElement* pElem = pRoot->FirstChildElement( "dubious" ) )
					if ( const char* pszText = pElem->GetText() ) strDubiousWords = Conv::Wide( pszText );
				if ( const tinyxml2::XMLElement* pElem = pRoot->FirstChildElement( "child" ) )
					if ( const char* pszText = pElem->GetText() ) strChildWords = Conv::Wide( pszText );
				bXmlLoaded = true;
			}
		}
	}

	// Load the adult filter from disk (legacy text format)
	if ( ! bXmlLoaded && pFile.Open( strFile.c_str(), CRazaFile::modeRead ) )
	{
		try
		{
			CBuffer pBuffer;
			uint32_t nLen = (uint32_t)pFile.GetLength();
			if ( !pBuffer.EnsureBuffer( nLen ) )
				RazaThrowUserException();

			pBuffer.m_nLength = (uint32_t)pFile.GetLength();
			pFile.Read( pBuffer.m_pBuffer, pBuffer.m_nLength );
			pFile.Close();

			pBuffer.ReadLine( strBlockedWords );	// Line 1: words that are blocked
			if ( strBlockedWords.length() && strBlockedWords[  0  ] == '#' )
				strBlockedWords.clear();
			pBuffer.ReadLine( strDubiousWords );	// Line 2: words that may be okay
			if ( strDubiousWords.length() && strDubiousWords[  0  ] == '#' )
				strDubiousWords.clear();
			pBuffer.ReadLine( strChildWords );		// Line 3: words for child pornography
			if ( strChildWords.length() && strChildWords[  0  ] == '#' )
				strChildWords.clear();
		}
		catch ( const CRazaException& )
		{
			if (pFile.m_hFile != CRazaFile::hFileNull) pFile.Close(); //Check if file is still open, if yes close
		}
	}

	// Insert some defaults if the load failed
	if ( strBlockedWords.empty() )
		strBlockedWords = L"xxx porn fuck cock cunt vagina pussy nude naked boobs breast hentai "
						  L"lesbian whore shit rape preteen hardcore lolita playboy penthouse "
						  L"topless r-rated x-rated dildo pr0n erotic sexy orgasm nipple fetish "
						  L"upskirt beastiality bestiality pedofil necrofil tits lolicon shemale fisting";
	if ( strDubiousWords.empty() )
		strDubiousWords = L"ass sex anal gay teen thong babe bikini viagra dick cum sluts";

	if ( strChildWords.empty() )
		strChildWords = L"child preteen";

	// Load the blocked words into the Adult Filter
	if ( strBlockedWords.length() > 3 )
	{
		const wchar_t* pszPtr = strBlockedWords.c_str();
		int32_t nWordLen = 3;
		CListCompat< std::wstring > pWords;

		int32_t nStart = 0, nPos = 0;
		for ( ; *pszPtr ; nPos++, pszPtr++ )
		{
			if ( *pszPtr == ' ' )
			{
				if ( nStart < nPos )
				{
					pWords.push_back( strBlockedWords.substr( (std::min)( size_t(  nStart ), strBlockedWords.size() ),  nPos - nStart  ) );
					nWordLen += ( nPos - nStart ) + 1;
				}
				nStart = nPos + 1;
			}
		}


		if ( nStart < nPos )
		{
			pWords.push_back( strBlockedWords.substr( (std::min)( size_t(  nStart ), strBlockedWords.size() ),  nPos - nStart  ) );
			nWordLen += ( nPos - nStart ) + 1;
		}

		m_pszBlockedWords = new wchar_t[ nWordLen ];
		wchar_t* pszFilter = m_pszBlockedWords;

		for ( POSITION pos = pWords.GetHeadPosition() ; pos ; )
		{
			std::wstring strWord( pWords.GetNext( pos ) );
			ToLower( strWord );

			CopyMemory( pszFilter, strWord.c_str(), sizeof(wchar_t) * ( strWord.length() + 1 ) );
			pszFilter += strWord.length() + 1;
		}

		*pszFilter++ = 0;
		*pszFilter++ = 0;
	}

	// Load the possibly blocked words into the Adult Filter
	if ( strDubiousWords.length() > 3 )
	{
		const wchar_t* pszPtr = strDubiousWords.c_str();
		int32_t nWordLen = 3;
		CListCompat< std::wstring > pWords;

		int32_t nStart = 0, nPos = 0;
		for ( ; *pszPtr ; nPos++, pszPtr++ )
		{
			if ( *pszPtr == ' ' )
			{
				if ( nStart < nPos )
				{
					pWords.push_back( strDubiousWords.substr( (std::min)( size_t(  nStart ), strDubiousWords.size() ),  nPos - nStart  ) );
					nWordLen += ( nPos - nStart ) + 1;
				}
				nStart = nPos + 1;
			}
		}

		if ( nStart < nPos )
		{
			pWords.push_back( strDubiousWords.substr( (std::min)( size_t(  nStart ), strDubiousWords.size() ),  nPos - nStart  ) );
			nWordLen += ( nPos - nStart ) + 1;
		}

		m_pszDubiousWords = new wchar_t[ nWordLen ];
		wchar_t* pszFilter = m_pszDubiousWords;

		for ( POSITION pos = pWords.GetHeadPosition() ; pos ; )
		{
			std::wstring strWord( pWords.GetNext( pos ) );
			ToLower( strWord );

			CopyMemory( pszFilter, strWord.c_str(), sizeof(wchar_t) * ( strWord.length() + 1 ) );
			pszFilter += strWord.length() + 1;
		}

		*pszFilter++ = 0;
		*pszFilter++ = 0;
	}

	// Load child pornography words into the Adult Filter
	if ( strChildWords.length() > 3 )
	{
		const wchar_t* pszPtr = strChildWords.c_str();
		int32_t nWordLen = 3;
		CListCompat< std::wstring > pWords;

		int32_t nStart = 0, nPos = 0;
		for ( ; *pszPtr ; nPos++, pszPtr++ )
		{
			if ( *pszPtr == ' ' )
			{
				if ( nStart < nPos )
				{
					pWords.push_back( strChildWords.substr( (std::min)( size_t(  nStart ), strChildWords.size() ),  nPos - nStart  ) );
					nWordLen += ( nPos - nStart ) + 1;
				}
				nStart = nPos + 1;
			}
		}

		if ( nStart < nPos )
		{
			pWords.push_back( strChildWords.substr( (std::min)( size_t(  nStart ), strChildWords.size() ),  nPos - nStart  ) );
			nWordLen += ( nPos - nStart ) + 1;
		}

		m_pszChildWords = new wchar_t[ nWordLen ];
		wchar_t* pszFilter = m_pszChildWords;

		for ( POSITION pos = pWords.GetHeadPosition() ; pos ; )
		{
			std::wstring strWord( pWords.GetNext( pos ) );
			ToLower( strWord );

			CopyMemory( pszFilter, strWord.c_str(), sizeof(wchar_t) * ( strWord.length() + 1 ) );
			pszFilter += strWord.length() + 1;
		}

		*pszFilter++ = 0;
		*pszFilter++ = 0;
	}
}

BOOL CAdultFilter::IsHitAdult(const wchar_t* pszText) const
{
	if ( pszText )
	{
		return IsFiltered( pszText );
	}
	return FALSE;
}

BOOL CAdultFilter::IsSearchFiltered(const wchar_t* pszText) const
{
	if ( Settings.Search.AdultFilter && pszText )
	{
		return IsFiltered( pszText );
	}
	return FALSE;
}


BOOL CAdultFilter::Censor(std::wstring& sText) const
{
	BOOL bModified = FALSE;

	// Check and replace blocked words
	for ( const wchar_t* pszWord = m_pszBlockedWords ; pszWord && *pszWord ; )
	{
		int32_t nWordLen = (int32_t)_tcslen( pszWord );
		if ( ReplaceNoCase( sText, pszWord, std::wstring( (size_t)nWordLen, L'*' ).c_str() ) )
			bModified = TRUE;
		pszWord += nWordLen + 1;
	}

	return bModified;
}

BOOL CAdultFilter::IsChildPornography(const wchar_t* pszText) const
{
	if ( pszText )
	{
		const wchar_t* pszWord;
		bool bFound = false;

		for ( pszWord = m_pszChildWords ; *pszWord ; )
		{
			if ( _tcsistr( pszText, pszWord ) != NULL )
			{
				bFound = true;
				break;
			}
			pszWord += _tcslen( pszWord ) + 1;
		}

		return ( bFound && IsFiltered( pszText ) );
	}

	return FALSE;
}

BOOL CAdultFilter::IsFiltered(const wchar_t* pszText) const
{
	if ( pszText )
	{
		const wchar_t* pszWord;

		// Check blocked words
		if ( m_pszBlockedWords )
		{
			for ( pszWord = m_pszBlockedWords ; *pszWord ; )
			{
				if ( _tcsistr( pszText, pszWord ) != NULL ) return TRUE;
				pszWord += _tcslen( pszWord ) + 1;
			}
		}

		// Check dubious words
		if ( m_pszDubiousWords )
		{
			size_t nDubiousWords = 0, nWordsPermitted = min( (int32_t)_tcslen( pszText ) / 8, 4 );

			for ( pszWord = m_pszDubiousWords ; *pszWord ; )
			{
				if ( _tcsistr( pszText, pszWord ) != NULL ) nDubiousWords++;
				if ( nDubiousWords > nWordsPermitted ) return TRUE;
				pszWord += _tcslen( pszWord ) + 1;
			}
		}
	}

	return FALSE;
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

	const GUID& guid = pRule->m_pGUID;
	{ std::string strVal = Conv::Utf8( std::wstring( Hashes::toGuid( (const uint8_t*)&guid ) ) ); if ( !strVal.empty() ) (pNode)->SetAttribute( "guid", strVal.c_str() ); };
}

static bool SecureRuleFromXML(const tinyxml2::XMLElement* pNode, CSecureRule* pRule)
{
	pRule->m_sComment = Conv::Wide( (pNode)->Attribute( "comment" ) );

	std::wstring strType = Conv::Wide( (pNode)->Attribute( "type" ) );

	if ( _wcsicmp( strType.c_str(), L"address" ) == 0 )
	{
		pRule->m_nType = CSecureRule::srAddress;

		uint32_t x[4];
		if ( _stscanf( Conv::Wide( (pNode)->Attribute( "address" ) ).c_str(), L"%u.%u.%u.%u",
			&x[0], &x[1], &x[2], &x[3] ) == 4 )
		{
			pRule->m_nIP[0] = (uint8_t)x[0]; pRule->m_nIP[1] = (uint8_t)x[1];
			pRule->m_nIP[2] = (uint8_t)x[2]; pRule->m_nIP[3] = (uint8_t)x[3];
		}

		if ( _stscanf( Conv::Wide( (pNode)->Attribute( "mask" ) ).c_str(), L"%u.%u.%u.%u",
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
	else if ( _wcsicmp( strType.c_str(), L"ipv6address" ) == 0 )
	{
		pRule->m_nType = CSecureRule::srAddressIPv6;
		pRule->m_nIPv6 = IN6_ADDR();
		IPv6FromString( Conv::Wide( (pNode)->Attribute( "address" ) ), &pRule->m_nIPv6 );
		pRule->m_nIPv6PrefixLen = (uint8_t)(uint32_t)(pNode)->UnsignedAttribute( "prefixLength", 128 );
	}
	else if ( _wcsicmp( strType.c_str(), L"content" ) == 0 )
	{
		pRule->m_nType = CSecureRule::srContentAny;

		std::wstring strMatch = Conv::Wide( (pNode)->Attribute( "match" ) );
		if ( _wcsicmp( strMatch.c_str(), L"all" ) == 0 )
			pRule->m_nType = CSecureRule::srContentAll;
		else if ( _wcsicmp( strMatch.c_str(), L"regexp" ) == 0 )
			pRule->m_nType = CSecureRule::srContentRegExp;

		pRule->SetContentWords( Conv::Wide( (pNode)->Attribute( "content" ) ) );
		if ( pRule->m_pContent == NULL )
			return false;
	}
	else
	{
		return false;
	}

	std::wstring strAction = Conv::Wide( (pNode)->Attribute( "action" ) );
	if ( _wcsicmp( strAction.c_str(), L"null" ) == 0 )
		pRule->m_nAction = CSecureRule::srNull;
	else if ( _wcsicmp( strAction.c_str(), L"accept" ) == 0 )
		pRule->m_nAction = CSecureRule::srAccept;
	else if ( _wcsicmp( strAction.c_str(), L"deny" ) == 0 || strAction.empty() )
		pRule->m_nAction = CSecureRule::srDeny;
	else
		return false;

	pRule->m_nExpire = (uint32_t)(pNode)->UnsignedAttribute( "expire" );
	pRule->m_nEver = (uint32_t)(pNode)->UnsignedAttribute( "ever" );

	if ( ! Hashes::fromGuid( Conv::Wide( (pNode)->Attribute( "guid" ) ).c_str(), &pRule->m_pGUID ) )
		ShareazaCreateGuid( &pRule->m_pGUID );

	pRule->MaskFix();

	return true;
}

void CSecurity::ToXML(tinyxml2::XMLElement* pNode)
{
	(pNode)->SetAttribute( "denyPolicy", m_bDenyPolicy != FALSE );

	for ( POSITION pos = GetIterator() ; pos ; )
		SecureRuleToXML( GetNext( pos ), pNode );

	for ( CAddressRuleMap::const_iterator i = m_pIPRules.begin() ; i != m_pIPRules.end() ; ++i )
		SecureRuleToXML( ( *i ).second, pNode );

	for ( CAddressIPv6RuleMap::const_iterator i = m_pIPv6Rules.begin() ; i != m_pIPv6Rules.end() ; ++i )
		SecureRuleToXML( ( *i ).second, pNode );
}

bool CSecurity::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == NULL || strcmp( pNode->Name(), "security" ) != 0 )
		return false;

	CQuickLock oLock( m_pSection );

	Clear();

	m_bDenyPolicy = (pNode)->BoolAttribute( "denyPolicy", false ) ? TRUE : FALSE;

	uint32_t nNow = static_cast< uint32_t >( time( NULL ) );

	for ( const tinyxml2::XMLElement* pRuleElem = pNode->FirstChildElement( "rule" ) ;
		pRuleElem != NULL ; pRuleElem = pRuleElem->NextSiblingElement( "rule" ) )
	{
		CSecureRule* pRule = new CSecureRule( FALSE );
		if ( ! SecureRuleFromXML( pRuleElem, pRule ) )
		{
			delete pRule;
			continue;
		}

		if ( pRule->IsExpired( nNow, TRUE ) )
		{
			delete pRule;
		}
		else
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
		}
	}

	return true;
}
