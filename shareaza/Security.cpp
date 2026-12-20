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

	if ( POSITION pos = m_pRules.Find( pRule ) )
	{
		m_pRules.RemoveAt( pos );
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

	POSITION posMe = m_pRules.Find( pRule );
	if ( posMe == NULL ) return;

	POSITION posOther = posMe;
	m_pRules.GetPrev( posOther );

	if ( posOther )
	{
		m_pRules.InsertBefore( posOther, pRule );
		m_pRules.RemoveAt( posMe );
	}
}

void CSecurity::MoveDown(CSecureRule* pRule)
{
	CQuickLock oLock( m_pSection );

	POSITION posMe = m_pRules.Find( pRule );
	if ( posMe == NULL ) return;

	POSITION posOther = posMe;
	m_pRules.GetNext( posOther );

	if ( posOther )
	{
		m_pRules.InsertAfter( posOther, pRule );
		m_pRules.RemoveAt( posMe );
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

void CSecurity::Ban(const CShareazaFile* pFile, int32_t nBanLength, BOOL bMessage, LPCTSTR szComment)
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
		pRule->m_sComment	= _T("Session Ban");
		break;
	case ban5Mins:
		pRule->m_nExpire	= tNow + 300;
		pRule->m_sComment	= _T("Temp Ignore");
		break;
	case ban30Mins:
		pRule->m_nExpire	= tNow + 1800;
		pRule->m_sComment	= _T("Temp Ignore");
		break;
	case ban2Hours:
		pRule->m_nExpire	= tNow + 7200;
		pRule->m_sComment	= _T("Temp Ignore");
		break;
	case banWeek:
		pRule->m_nExpire	= tNow + 604800;
		pRule->m_sComment	= _T("Client Block");
		break;
	case banForever:
		pRule->m_nExpire	= CSecureRule::srIndefinite;
		pRule->m_sComment	= _T("Ban");
		break;
	default:
		pRule->m_nExpire	= CSecureRule::srSession;
		pRule->m_sComment	= _T("Session Ban");
	}

	if ( szComment )
		pRule->m_sComment = szComment;

	if ( pFile && ( pFile->m_oSHA1 || pFile->m_oED2K || pFile->m_oTiger ||
		pFile->m_oMD5 || pFile->m_oBTH ) )
	{
		pRule->m_nType = CSecureRule::srContentAny;
		pRule->SetContentWords(
			( pFile->m_oSHA1  ? pFile->m_oSHA1.toUrn()  + _T(" ") : CString() ) +
			( pFile->m_oED2K  ? pFile->m_oED2K.toUrn()  + _T(" ") : CString() ) +
			( pFile->m_oTiger ? pFile->m_oTiger.toUrn() + _T(" ") : CString() ) +
			( pFile->m_oMD5   ? pFile->m_oMD5.toUrn()   + _T(" ") : CString() ) +
			( pFile->m_oBTH   ? pFile->m_oBTH.toUrn()             : CString() ) );
	}

	Add( pRule );

	if ( bMessage && pFile )
		theApp.Message( MSG_NOTICE, IDS_SECURITY_BLOCKED, (LPCTSTR)pFile->m_sName );
}

void CSecurity::Ban(const IN_ADDR* pAddress, int32_t nBanLength, BOOL bMessage, LPCTSTR szComment)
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
		pIPRule->m_sComment	= _T("Session Ban");
		break;
	case ban5Mins:
		pIPRule->m_nExpire	= tNow + 300;
		pIPRule->m_sComment	= _T("Temp Ignore");
		break;
	case ban30Mins:
		pIPRule->m_nExpire	= tNow + 1800;
		pIPRule->m_sComment	= _T("Temp Ignore");
		break;
	case ban2Hours:
		pIPRule->m_nExpire	= tNow + 7200;
		pIPRule->m_sComment	= _T("Temp Ignore");
		break;
	case banWeek:
		pIPRule->m_nExpire	= tNow + 604800;
		pIPRule->m_sComment	= _T("Client Block");
		break;
	case banForever:
		pIPRule->m_nExpire	= CSecureRule::srIndefinite;
		pIPRule->m_sComment	= _T("Ban");
		break;
	default:
		pIPRule->m_nExpire	= CSecureRule::srSession;
		pIPRule->m_sComment	= _T("Session Ban");
	}

	if ( szComment )
		pIPRule->m_sComment = szComment;

	CopyMemory( pIPRule->m_nIP, pAddress, sizeof pIPRule->m_nIP );

	Add( pIPRule );

	if ( bMessage )
	{
		theApp.Message( MSG_NOTICE, IDS_SECURITY_BLOCKED,
			(LPCTSTR)CString( inet_ntoa( *pAddress ) ) );
	}
}

void CSecurity::Ban(const IN6_ADDR* pAddress, int32_t nBanLength, BOOL bMessage, LPCTSTR szComment)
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
		pIPRule->m_sComment	= _T("Session Ban");
		break;
	case ban5Mins:
		pIPRule->m_nExpire	= tNow + 300;
		pIPRule->m_sComment	= _T("Temp Ignore");
		break;
	case ban30Mins:
		pIPRule->m_nExpire	= tNow + 1800;
		pIPRule->m_sComment	= _T("Temp Ignore");
		break;
	case ban2Hours:
		pIPRule->m_nExpire	= tNow + 7200;
		pIPRule->m_sComment	= _T("Temp Ignore");
		break;
	case banWeek:
		pIPRule->m_nExpire	= tNow + 604800;
		pIPRule->m_sComment	= _T("Client Block");
		break;
	case banForever:
		pIPRule->m_nExpire	= CSecureRule::srIndefinite;
		pIPRule->m_sComment	= _T("Ban");
		break;
	default:
		pIPRule->m_nExpire	= CSecureRule::srSession;
		pIPRule->m_sComment	= _T("Session Ban");
	}

	if ( szComment )
		pIPRule->m_sComment = szComment;

	pIPRule->m_nIPv6 = *pAddress;

	Add( pIPRule );

	if ( bMessage )
	{
		theApp.Message( MSG_NOTICE, IDS_SECURITY_BLOCKED,
			(LPCTSTR) IPv6ToString( pAddress ) );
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

BOOL CSecurity::IsDenied(LPCTSTR pszContent)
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

BOOL CSecurity::IsDenied(const CQuerySearch* pQuery, const CString& strContent)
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
	CString strFile = Settings.General.UserPath + _T("\\Data\\Security.dat");

	// New format: semantic XML document
	if ( PathFileExists( strFile ) )
	{
		tinyxml2::XMLDocument* pDoc = ( [&]() -> tinyxml2::XMLDocument* { tinyxml2::XMLDocument* pXmlDoc = new tinyxml2::XMLDocument(); if ( pXmlDoc->LoadFile( CStringA( CString( strFile ) ) ) != tinyxml2::XML_SUCCESS || pXmlDoc->RootElement() == NULL ) { delete pXmlDoc; return NULL; } return pXmlDoc; }() );
		if ( pDoc != NULL )
		{
			bool bLoaded = false;
			try
			{
				bLoaded = FromXML( pDoc->RootElement() );
			}
			catch ( CRazaException* pException )
			{
				pException->Delete();
			}

			delete pDoc;

			if ( ! bLoaded )
				theApp.Message( MSG_ERROR, _T("Failed to load security rules: %s"), (LPCTSTR)strFile );

			return bLoaded ? TRUE : FALSE;
		}
	}

	// Not valid XML
	theApp.Message( MSG_ERROR, _T("Failed to load security rules: %s"), (LPCTSTR)strFile );
	return FALSE;
}

BOOL CSecurity::Save()
{
	CString strTemp = Settings.General.UserPath + _T("\\Data\\Security.tmp");
	CString strFile = Settings.General.UserPath + _T("\\Data\\Security.dat");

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
	catch ( CRazaException* pException )
	{
		pException->Delete();
		DeleteFile( strTemp );
		theApp.Message( MSG_ERROR, _T("Failed to save security rules: %s"), (LPCTSTR)strTemp );
		return FALSE;
	}

	if ( ! ( [&]() -> bool { tinyxml2::XMLPrinter oPrinter( NULL, false, 0 ); oDoc.Print( &oPrinter ); size_t nXmlSize = oPrinter.CStrSize(); if ( nXmlSize > 0 && oPrinter.CStr()[ nXmlSize - 1 ] == 0 ) nXmlSize--; CFile pXmlFile; if ( ! pXmlFile.Open( strTemp, CFile::modeWrite | CFile::modeCreate | CFile::osWriteThrough ) ) return false; try { if ( nXmlSize ) pXmlFile.Write( oPrinter.CStr(), (UINT)nXmlSize ); pXmlFile.Close(); } catch ( CRazaException* pException ) { pXmlFile.Abort(); pException->Delete(); return false; } return true; }() ) )
	{
		DeleteFile( strTemp );
		theApp.Message( MSG_ERROR, _T("Failed to save security rules: %s"), (LPCTSTR)strTemp );
		return FALSE;
	}

	if ( ! MoveFileEx( strTemp, strFile, MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING ) )
	{
		DeleteFile( strTemp );
		theApp.Message( MSG_ERROR, _T("Failed to save security rules: %s"), (LPCTSTR)strFile );
		return FALSE;
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CSecurity XML

LPCTSTR CSecurity::xmlns = _T("http://www.shareaza.com/schemas/Security.xsd");

CXMLElement* CSecurity::ToXML(BOOL bRules)
{
	CXMLElement* pXML = new CXMLElement( NULL, _T("security") );
	pXML->AddAttribute( _T("xmlns"), CSecurity::xmlns );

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
	if ( ! pXML->IsNamed( _T("security") ) ) return FALSE;

	int32_t nCount = 0;

	for ( POSITION pos = pXML->GetElementIterator() ; pos ; )
	{
		CXMLElement* pElement = pXML->GetNextElement( pos );

		if ( pElement->IsNamed( _T("rule") ) )
		{
			CQuickLock oLock( m_pSection );
			CSecureRule* pRule	= NULL;
			CString strGUID		= pElement->GetAttributeValue( _T("guid") );
			BOOL bExisting		= FALSE;
			GUID pGUID;

			if ( Hashes::fromGuid( strGUID, &pGUID ) )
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

BOOL CSecurity::Import(LPCTSTR pszFile)
{
	CBuffer pBuffer;
	CFile pFile;

	if ( ! pFile.Open( pszFile, CFile::modeRead ) ) return FALSE;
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
		CString strLine;

		while ( pBuffer.ReadLine( strLine ) )
		{
			strLine.TrimLeft();
			strLine.TrimRight();
			if ( strLine.IsEmpty() ) continue;
			if ( strLine.GetAt( 0 ) == ';' ) continue;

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

BOOL CSecurity::IsClientBad(const CString& sUserAgent) const
{
	// No user agent- assume bad
	if ( sUserAgent.IsEmpty() )							return TRUE; // They allowed to connect but no searches were performed

	// Bad/unapproved versions of Shareaza
	// Really obsolete versions of Shareaza should be blocked. (they may have bad settings)
	if ( LPCTSTR szVersion = _tcsistr( sUserAgent, _T("shareaza") ) )
	{
		szVersion += 8;
		if ( _tcsistr( szVersion, _T(" 0.") ) )			return TRUE;
		if ( _tcsistr( szVersion, _T(" 1.") ) )			return TRUE;	// There can be some 1.x versions of the real Shareaza but most are fakes
		if ( _tcsistr( szVersion, _T(" 2.0") ) )		return TRUE;	// There is also a Shareaza rip-off that identify as Shareaza 2.0.0.0 (The real Shareaza 2.0.0.0 is so old and bad)
		if ( _tcsistr( szVersion, _T(" 3.0") ) )		return TRUE;
		if ( _tcsistr( szVersion, _T(" 3.1") ) )		return TRUE;
		if ( _tcsistr( szVersion, _T(" 3.2") ) )		return TRUE;
		if ( _tcsistr( szVersion, _T(" 3.3") ) )		return TRUE;
		if ( _tcsistr( szVersion, _T(" 3.4") ) )		return TRUE;
		if ( _tcsistr( szVersion, _T(" 6.") ) )			return TRUE;
		if ( _tcsistr( szVersion, _T(" 7.") ) )			return TRUE;
		if ( _tcsistr( szVersion, _T(" pro") ) )		return TRUE;
		return FALSE;
	}

	// LimeWire
	if ( LPCTSTR szVersion = _tcsistr( sUserAgent, _T("LimeWire") ) )
	{
		szVersion += 8;
		return FALSE;
	}

	// Dianlei: Shareaza rip-off
	// add only based on alpha code, need verification for others
	if ( LPCTSTR szVersion = _tcsistr( sUserAgent, _T("Dianlei") ) )
	{
		szVersion += 7;
		if ( _tcsistr( szVersion, _T(" 1.") ) )			return TRUE;
		if ( _tcsistr( szVersion, _T(" 0.") ) )			return TRUE;
		return FALSE;
	}

	// BearShare
	if ( LPCTSTR szVersion = _tcsistr( sUserAgent, _T("BearShare") ) )
	{
		szVersion += 9;
		if ( _tcsistr( szVersion, _T(" Lite") ) )		return TRUE;
		if ( _tcsistr( szVersion, _T(" Pro") ) )		return TRUE;
		if ( _tcsistr( szVersion, _T(" MP3") ) ) 		return TRUE;	// GPL breaker
		if ( _tcsistr( szVersion, _T(" Music") ) ) 		return TRUE;	// GPL breaker
		if ( _tcsistr( szVersion, _T(" 6.") ) ) 		return TRUE;	// iMesh
		return FALSE;
	}

	// iMesh
	if ( _tcsistr( sUserAgent, _T("iMesh") ) )						return TRUE;

	// Identified Shareaza Leecher Mod
	if ( _tcsistr( sUserAgent, _T("eMule mod (4)") ) )				return TRUE;

	// Fildelarprogram
	if ( _tcsistr( sUserAgent, _T("Fildelarprogram") ) )			return TRUE;

	// Trilix
	if ( _tcsistr( sUserAgent, _T("Trilix") ) )						return TRUE;

	// Gnutella Turbo (Look into this client some more)
	if ( _tcsistr( sUserAgent, _T("Gnutella Turbo") ) )				return TRUE;

	// Mastermax File Sharing
	if ( _tcsistr( sUserAgent, _T("Mastermax File Sharing") ) )		return TRUE;

	// Fastload.TV
	if ( _tcsistr( sUserAgent, _T("Fastload.TV") ) )				return TRUE;

	// GPL breakers- Clients violating the GPL
	// See http://www.gnu.org/copyleft/gpl.html
	// Some other breakers outside the list

	if ( _tcsistr( sUserAgent, _T("K-Lite") ) )						return TRUE; // Is it bad?

	if ( _tcsistr( sUserAgent, _T("SlingerX") ) )					return TRUE; // Rip-off with bad tweaks

	if ( _tcsistr( sUserAgent, _T("C -3.0.1") ) )					return TRUE;

	if ( _tcsistr( sUserAgent, _T("vagaa") ) )						return TRUE; // Not clear why it's bad

	if ( _tcsistr( sUserAgent, _T("mxie") ) )						return TRUE; // Leechers, do not allow to connect

	if ( _tcsistr( sUserAgent, _T("WinMX") ) )						return TRUE;

	if ( _tcsistr( sUserAgent, _T("eTomi") ) )						return TRUE; // outdated rip-off

	// Unknown- Assume OK
	return FALSE;
}

BOOL CSecurity::IsClientBanned(const CString& sUserAgent)
{
	// No user agent- assume OK
	if ( sUserAgent.IsEmpty() )										return FALSE;

	// i2hub - leecher client. (Tested, does not upload)
	if ( _tcsistr( sUserAgent, _T("i2hub 2.0") ) )					return TRUE;

	// foxy - leecher client. (Tested, does not upload)
	// having something like Authentication which is not defined on specification
	if ( _tcsistr( sUserAgent, _T("foxy") ) )						return TRUE;

	// Check by content filter
	// TODO: Implement user agent filter type
	return IsDenied( sUserAgent );
}

BOOL CSecurity::IsAgentBlocked(const CString& sUserAgent) const
{
	// The remote computer didn't send a "User-Agent", or it sent whitespace
	if ( sUserAgent.IsEmpty() )										return TRUE;

	// Loop through the list of programs to block
	for ( string_set::const_iterator i = Settings.Uploads.BlockAgents.begin() ;
		i != Settings.Uploads.BlockAgents.end(); ++i )
	{
		if ( _tcsistr( sUserAgent, *i ) )							return TRUE;
	}

	// Allow it
	return FALSE;
}

BOOL CSecurity::IsVendorBlocked(const CString& sVendor) const
{
	// foxy - leecher client. (Tested, does not upload)
	// having something like Authentication which is not defined on specification
	if ( _tcsistr( sVendor, _T("foxy") ) )							return TRUE;

	// Allow it
	return FALSE;
}

CLiveList* CSecurity::GetList() const
{
	CQuickLock oLock( m_pSection );

	CLiveList* pLiveList = new CLiveList( 6, (UINT)GetCount() + (UINT)GetCount() / 4u );

	if ( CLiveItem* pDefault = pLiveList->Add( (LPVOID)0 ) )
	{
		pDefault->Set( 0, _T("Default Policy") );
		pDefault->Set( 1, m_bDenyPolicy ? _T("Deny") : _T("Accept") );
		pDefault->Set( 3, _T("X") );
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
	CFile pFile;
	CString strFile = Settings.General.Path + _T("\\Data\\AdultFilter.dat");
	CString strBlockedWords, strDubiousWords, strChildWords;

	// Delete current adult filters (if present)
	if ( m_pszBlockedWords ) delete [] m_pszBlockedWords;
	m_pszBlockedWords = NULL;

	if ( m_pszDubiousWords ) delete [] m_pszDubiousWords;
	m_pszDubiousWords = NULL;

	if ( m_pszChildWords ) delete [] m_pszChildWords;
	m_pszChildWords = NULL;

	bool bXmlLoaded = false;

	// New format: semantic XML document
	if ( PathFileExists( strFile ) )
	{
		tinyxml2::XMLDocument oDoc;
		if ( oDoc.LoadFile( CStringA( strFile ) ) == tinyxml2::XML_SUCCESS )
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
	if ( ! bXmlLoaded && pFile.Open( strFile, CFile::modeRead ) )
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
			if ( strBlockedWords.GetLength() && strBlockedWords.GetAt( 0 ) == '#' )
				strBlockedWords.Empty();
			pBuffer.ReadLine( strDubiousWords );	// Line 2: words that may be okay
			if ( strDubiousWords.GetLength() && strDubiousWords.GetAt( 0 ) == '#' )
				strDubiousWords.Empty();
			pBuffer.ReadLine( strChildWords );		// Line 3: words for child pornography
			if ( strChildWords.GetLength() && strChildWords.GetAt( 0 ) == '#' )
				strChildWords.Empty();
		}
		catch ( CRazaException* pException )
		{
			if (pFile.m_hFile != CFile::hFileNull) pFile.Close(); //Check if file is still open, if yes close
			pException->Delete();
		}
	}

	// Insert some defaults if the load failed
	if ( strBlockedWords.IsEmpty() )
		strBlockedWords = L"xxx porn fuck cock cunt vagina pussy nude naked boobs breast hentai "
						  L"lesbian whore shit rape preteen hardcore lolita playboy penthouse "
						  L"topless r-rated x-rated dildo pr0n erotic sexy orgasm nipple fetish "
						  L"upskirt beastiality bestiality pedofil necrofil tits lolicon shemale fisting";
	if ( strDubiousWords.IsEmpty() )
		strDubiousWords = L"ass sex anal gay teen thong babe bikini viagra dick cum sluts";

	if ( strChildWords.IsEmpty() )
		strChildWords = L"child preteen";

	// Load the blocked words into the Adult Filter
	if ( strBlockedWords.GetLength() > 3 )
	{
		LPCTSTR pszPtr = strBlockedWords;
		int32_t nWordLen = 3;
		CListCompat< CString > pWords;

		int32_t nStart = 0, nPos = 0;
		for ( ; *pszPtr ; nPos++, pszPtr++ )
		{
			if ( *pszPtr == ' ' )
			{
				if ( nStart < nPos )
				{
					pWords.push_back( strBlockedWords.Mid( nStart, nPos - nStart ) );
					nWordLen += ( nPos - nStart ) + 1;
				}
				nStart = nPos + 1;
			}
		}


		if ( nStart < nPos )
		{
			pWords.push_back( strBlockedWords.Mid( nStart, nPos - nStart ) );
			nWordLen += ( nPos - nStart ) + 1;
		}

		m_pszBlockedWords = new TCHAR[ nWordLen ];
		LPTSTR pszFilter = m_pszBlockedWords;

		for ( POSITION pos = pWords.GetHeadPosition() ; pos ; )
		{
			CString strWord( pWords.GetNext( pos ) );
			ToLower( strWord );

			CopyMemory( pszFilter, (LPCTSTR)strWord, sizeof(TCHAR) * ( strWord.GetLength() + 1 ) );
			pszFilter += strWord.GetLength() + 1;
		}

		*pszFilter++ = 0;
		*pszFilter++ = 0;
	}

	// Load the possibly blocked words into the Adult Filter
	if ( strDubiousWords.GetLength() > 3 )
	{
		LPCTSTR pszPtr = strDubiousWords;
		int32_t nWordLen = 3;
		CListCompat< CString > pWords;

		int32_t nStart = 0, nPos = 0;
		for ( ; *pszPtr ; nPos++, pszPtr++ )
		{
			if ( *pszPtr == ' ' )
			{
				if ( nStart < nPos )
				{
					pWords.push_back( strDubiousWords.Mid( nStart, nPos - nStart ) );
					nWordLen += ( nPos - nStart ) + 1;
				}
				nStart = nPos + 1;
			}
		}

		if ( nStart < nPos )
		{
			pWords.push_back( strDubiousWords.Mid( nStart, nPos - nStart ) );
			nWordLen += ( nPos - nStart ) + 1;
		}

		m_pszDubiousWords = new TCHAR[ nWordLen ];
		LPTSTR pszFilter = m_pszDubiousWords;

		for ( POSITION pos = pWords.GetHeadPosition() ; pos ; )
		{
			CString strWord( pWords.GetNext( pos ) );
			ToLower( strWord );

			CopyMemory( pszFilter, (LPCTSTR)strWord, sizeof(TCHAR) * ( strWord.GetLength() + 1 ) );
			pszFilter += strWord.GetLength() + 1;
		}

		*pszFilter++ = 0;
		*pszFilter++ = 0;
	}

	// Load child pornography words into the Adult Filter
	if ( strChildWords.GetLength() > 3 )
	{
		LPCTSTR pszPtr = strChildWords;
		int32_t nWordLen = 3;
		CListCompat< CString > pWords;

		int32_t nStart = 0, nPos = 0;
		for ( ; *pszPtr ; nPos++, pszPtr++ )
		{
			if ( *pszPtr == ' ' )
			{
				if ( nStart < nPos )
				{
					pWords.push_back( strChildWords.Mid( nStart, nPos - nStart ) );
					nWordLen += ( nPos - nStart ) + 1;
				}
				nStart = nPos + 1;
			}
		}

		if ( nStart < nPos )
		{
			pWords.push_back( strChildWords.Mid( nStart, nPos - nStart ) );
			nWordLen += ( nPos - nStart ) + 1;
		}

		m_pszChildWords = new TCHAR[ nWordLen ];
		LPTSTR pszFilter = m_pszChildWords;

		for ( POSITION pos = pWords.GetHeadPosition() ; pos ; )
		{
			CString strWord( pWords.GetNext( pos ) );
			ToLower( strWord );

			CopyMemory( pszFilter, (LPCTSTR)strWord, sizeof(TCHAR) * ( strWord.GetLength() + 1 ) );
			pszFilter += strWord.GetLength() + 1;
		}

		*pszFilter++ = 0;
		*pszFilter++ = 0;
	}
}

BOOL CAdultFilter::IsHitAdult(LPCTSTR pszText) const
{
	if ( pszText )
	{
		return IsFiltered( pszText );
	}
	return FALSE;
}

BOOL CAdultFilter::IsSearchFiltered(LPCTSTR pszText) const
{
	if ( Settings.Search.AdultFilter && pszText )
	{
		return IsFiltered( pszText );
	}
	return FALSE;
}


BOOL CAdultFilter::Censor(CString& sText) const
{
	BOOL bModified = FALSE;

	// Check and replace blocked words
	for ( LPCTSTR pszWord = m_pszBlockedWords ; pszWord && *pszWord ; )
	{
		int32_t nWordLen = (int32_t)_tcslen( pszWord );
		if ( ReplaceNoCase( sText, pszWord, CString( _T('*'), nWordLen ) ) )
			bModified = TRUE;
		pszWord += nWordLen + 1;
	}

	return bModified;
}

BOOL CAdultFilter::IsChildPornography(LPCTSTR pszText) const
{
	if ( pszText )
	{
		LPCTSTR pszWord;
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

BOOL CAdultFilter::IsFiltered(LPCTSTR pszText) const
{
	if ( pszText )
	{
		LPCTSTR pszWord;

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
			{ std::string strVal = Conv::Utf8( _T("address") ); if ( !strVal.empty() ) (pNode)->SetAttribute( "type", strVal.c_str() ); };
			CString strValue;
			strValue.Format( _T("%u.%u.%u.%u"),
				pRule->m_nIP[0], pRule->m_nIP[1], pRule->m_nIP[2], pRule->m_nIP[3] );
			{ std::string strVal = Conv::Utf8( strValue ); if ( !strVal.empty() ) (pNode)->SetAttribute( "address", strVal.c_str() ); };
			strValue.Format( _T("%u.%u.%u.%u"),
				pRule->m_nMask[0], pRule->m_nMask[1], pRule->m_nMask[2], pRule->m_nMask[3] );
			{ std::string strVal = Conv::Utf8( strValue ); if ( !strVal.empty() ) (pNode)->SetAttribute( "mask", strVal.c_str() ); };
			break;
		}
	case CSecureRule::srAddressIPv6:
		{
			{ std::string strVal = Conv::Utf8( _T("ipv6address") ); if ( !strVal.empty() ) (pNode)->SetAttribute( "type", strVal.c_str() ); };
			{ std::string strVal = Conv::Utf8( IPv6ToString( &pRule->m_nIPv6, false ) ); if ( !strVal.empty() ) (pNode)->SetAttribute( "address", strVal.c_str() ); }
			(pNode)->SetAttribute( "prefixLength", (uint32_t)pRule->m_nIPv6PrefixLen );
			break;
		}
	case CSecureRule::srContentAny:
	case CSecureRule::srContentAll:
	case CSecureRule::srContentRegExp:
		{
			{ std::string strVal = Conv::Utf8( _T("content") ); if ( !strVal.empty() ) (pNode)->SetAttribute( "type", strVal.c_str() ); };
			LPCTSTR pszMatch = _T("any");
			if ( pRule->m_nType == CSecureRule::srContentAll )
				pszMatch = _T("all");
			else if ( pRule->m_nType == CSecureRule::srContentRegExp )
				pszMatch = _T("regexp");
			{ std::string strVal = Conv::Utf8( pszMatch ); if ( !strVal.empty() ) (pNode)->SetAttribute( "match", strVal.c_str() ); };
			{ std::string strVal = Conv::Utf8( pRule->GetContentWords() ); if ( !strVal.empty() ) (pNode)->SetAttribute( "content", strVal.c_str() ); };
			break;
		}
	}

	LPCTSTR pszAction = _T("null");
	if ( pRule->m_nAction == CSecureRule::srAccept )
		pszAction = _T("accept");
	else if ( pRule->m_nAction == CSecureRule::srDeny )
		pszAction = _T("deny");
	{ std::string strVal = Conv::Utf8( pszAction ); if ( !strVal.empty() ) (pNode)->SetAttribute( "action", strVal.c_str() ); };

	(pNode)->SetAttribute( "expire", (uint32_t)pRule->m_nExpire );
	(pNode)->SetAttribute( "ever", (uint32_t)pRule->m_nEver );

	const GUID& guid = pRule->m_pGUID;
	{ std::string strVal = Conv::Utf8( CString( Hashes::toGuid( (const uint8_t*)&guid ) ) ); if ( !strVal.empty() ) (pNode)->SetAttribute( "guid", strVal.c_str() ); };
}

static bool SecureRuleFromXML(const tinyxml2::XMLElement* pNode, CSecureRule* pRule)
{
	pRule->m_sComment = Conv::Wide( (pNode)->Attribute( "comment" ) );

	CString strType = Conv::Wide( (pNode)->Attribute( "type" ) );

	if ( strType.CompareNoCase( _T("address") ) == 0 )
	{
		pRule->m_nType = CSecureRule::srAddress;

		uint32_t x[4];
		if ( _stscanf( Conv::Wide( (pNode)->Attribute( "address" ) ), _T("%u.%u.%u.%u"),
			&x[0], &x[1], &x[2], &x[3] ) == 4 )
		{
			pRule->m_nIP[0] = (uint8_t)x[0]; pRule->m_nIP[1] = (uint8_t)x[1];
			pRule->m_nIP[2] = (uint8_t)x[2]; pRule->m_nIP[3] = (uint8_t)x[3];
		}

		if ( _stscanf( Conv::Wide( (pNode)->Attribute( "mask" ) ), _T("%u.%u.%u.%u"),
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
	else if ( strType.CompareNoCase( _T("ipv6address") ) == 0 )
	{
		pRule->m_nType = CSecureRule::srAddressIPv6;
		pRule->m_nIPv6 = IN6_ADDR();
		IPv6FromString( Conv::Wide( (pNode)->Attribute( "address" ) ), &pRule->m_nIPv6 );
		pRule->m_nIPv6PrefixLen = (uint8_t)(uint32_t)(pNode)->UnsignedAttribute( "prefixLength", 128 );
	}
	else if ( strType.CompareNoCase( _T("content") ) == 0 )
	{
		pRule->m_nType = CSecureRule::srContentAny;

		CString strMatch = Conv::Wide( (pNode)->Attribute( "match" ) );
		if ( strMatch.CompareNoCase( _T("all") ) == 0 )
			pRule->m_nType = CSecureRule::srContentAll;
		else if ( strMatch.CompareNoCase( _T("regexp") ) == 0 )
			pRule->m_nType = CSecureRule::srContentRegExp;

		pRule->SetContentWords( Conv::Wide( (pNode)->Attribute( "content" ) ) );
		if ( pRule->m_pContent == NULL )
			return false;
	}
	else
	{
		return false;
	}

	CString strAction = Conv::Wide( (pNode)->Attribute( "action" ) );
	if ( strAction.CompareNoCase( _T("null") ) == 0 )
		pRule->m_nAction = CSecureRule::srNull;
	else if ( strAction.CompareNoCase( _T("accept") ) == 0 )
		pRule->m_nAction = CSecureRule::srAccept;
	else if ( strAction.CompareNoCase( _T("deny") ) == 0 || strAction.IsEmpty() )
		pRule->m_nAction = CSecureRule::srDeny;
	else
		return false;

	pRule->m_nExpire = (uint32_t)(pNode)->UnsignedAttribute( "expire" );
	pRule->m_nEver = (uint32_t)(pNode)->UnsignedAttribute( "ever" );

	if ( ! Hashes::fromGuid( Conv::Wide( (pNode)->Attribute( "guid" ) ), &pRule->m_pGUID ) )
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
