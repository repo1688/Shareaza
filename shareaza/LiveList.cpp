#include "StdAfx.h"
#include "Shareaza.h"
#include "LiveList.h"


//////////////////////////////////////////////////////////////////////
// CLiveList construction
// Phase 1：去掉 IMPLEMENT_DYNAMIC(CLiveList, CObject)

CLiveList::CLiveList(int32_t nColumns, UINT nHash) :
	m_nColumns ( nColumns )
{
	m_pItems.reserve( GetBestHashTableSize( nHash ) );
}

CLiveList::~CLiveList()
{
	Clear();
}

//////////////////////////////////////////////////////////////////////
// CLiveList clear

void CLiveList::Clear()
{
	assert( (this) != NULL );

	CQuickLock oLock( m_pSection );

	// Phase 3: CMap POSITION 遍历 → range-for
	for ( auto& [key, pItem] : m_pItems )
	{
		assert( (pItem) != NULL );
		delete pItem;
	}
	m_pItems.clear();
}

//////////////////////////////////////////////////////////////////////
// CLiveList add

CLiveItem* CLiveList::Add(DWORD_PTR nParam)
{
	assert( (this) != NULL );

	CLiveItem* pItem = new CLiveItem( m_nColumns, nParam );
	assert( (pItem) != NULL );
	m_pItems[ nParam ] = pItem;
	return pItem;
}

CLiveItem* CLiveList::Add(LPVOID pParam)
{
	assert( (this) != NULL );

	return Add( (DWORD_PTR)pParam );
}

//////////////////////////////////////////////////////////////////////
// CLiveItem construction
// Phase 1：去掉 IMPLEMENT_DYNAMIC(CLiveItem, CObject)

CLiveItem::CLiveItem(int32_t nColumns, DWORD_PTR nParam) :
	m_bModified		( true ),
	m_nModified		( 0xffffffff ),
	m_nParam		( nParam ),
	m_nMaskOverlay	( 0 ),
	m_nMaskState	( 0 ),
	m_bOld			( false )
{
	m_nImage.resize( nColumns );
	m_pColumn.resize( nColumns );

	for ( int32_t i = 0; i < nColumns; ++i )
		m_nImage[ i ] = -1;
}

CLiveItem::~CLiveItem()
{
}

//////////////////////////////////////////////////////////////////////
// CLiveItem set

void CLiveItem::Set(int32_t nColumn, const CString& sText)
{
	assert( (this) != NULL );
	assert( nColumn >= 0 && nColumn < (int32_t)m_pColumn.size() );

	if ( m_pColumn[ nColumn ] != sText )
	{
		m_bModified = true;
		m_nModified = m_nModified | ( 1 << nColumn );
	}
	m_pColumn[ nColumn ] = sText;
}

void CLiveItem::SetImage(int32_t nColumn, int32_t nImage)
{
	assert( (this) != NULL );
	assert( nColumn >= 0 && nColumn < (int32_t)m_nImage.size() );

	m_bModified = ( m_nImage[ nColumn ] != nImage );
	m_nImage[ nColumn ] = nImage;
}

void CLiveItem::SetMaskOverlay(UINT nMaskOverlay)
{
	assert( (this) != NULL );

	m_bModified = ( m_nMaskOverlay != nMaskOverlay );
	m_nMaskOverlay = nMaskOverlay;
}

//////////////////////////////////////////////////////////////////////
// CLiveItem format

void CLiveItem::Format(int32_t nColumn, LPCTSTR pszFormat, ...)
{
	assert( (this) != NULL );
	assert( pszFormat );
	assert( nColumn >= 0 && nColumn < (int32_t)m_pColumn.size() );

	TCHAR szBuffer[1024];
	va_list pArgs;

	va_start( pArgs, pszFormat );
	_vsntprintf_s( szBuffer, sizeof( szBuffer ) / sizeof( TCHAR ), pszFormat, pArgs );
	szBuffer[ sizeof( szBuffer ) / sizeof( TCHAR ) - 1 ] = 0;
	va_end( pArgs );

	if ( m_pColumn[ nColumn ] != szBuffer )
	{
		m_bModified = true;
		m_nModified = m_nModified | ( 1 << nColumn );
	}
	m_pColumn[ nColumn ] = szBuffer;
}

//////////////////////////////////////////////////////////////////////
// Parse IP addresses like "xxx.xxx.xxx.xxx\0" and "xxx.xxx.xxx.xxx/"
// (IP stored in host byte order)

inline BOOL atoip (LPCTSTR c, uint32_t& addr)
{
	uint32_t digit = 0;
	uint32_t num = 0;
	addr = 0;
	for ( ; ; c++ )
	{
		if ( *c >= _T('0') && *c <= _T('9') )
		{
			num = num * 10 + ( *c - _T('0') );
			if ( num > 255 )
				break;				// too big octet
		}
		else if ( *c == _T('.') || *c == _T('\0') || *c == _T('/') )
		{
			addr = ( addr << 8 ) | num;
			num = 0;
			digit++;
			if ( digit == 4 )
			{
				if ( *c == _T('.') )
					break;			// too long
		else
					return TRUE;	// it's IP!
			}
			if ( *c == _T('\0') || *c == _T('/') )
				break;				// too short
		}
		else
			break;
	}
	addr = 0xffffffff;
	return FALSE;					// invalid symbol
}

int32_t CLiveList::SortProc(LPCTSTR sA, LPCTSTR sB, BOOL bNumeric)
{
	uint32_t ipA, ipB;
	if ( atoip( sA, ipA ) && atoip( sB, ipB ) )
	{
		TCHAR* pA = (TCHAR*)_tcschr( sA, '/' );
		TCHAR* pB = (TCHAR*)_tcschr( sB, '/' );
		uint32_t maskA = 0xffffffff, maskB = 0xffffffff;
		if ( ( ! pA || atoip( pA + 1, maskA ) ) && 
			 ( ! pB || atoip( pB + 1, maskB ) ) )
		{
			QWORD nA = ( ( (QWORD) ipA ) << 32 ) | maskA;
			QWORD nB = ( ( (QWORD) ipB ) << 32 ) | maskB;
			if ( nA < nB )
				return -1;
			else if ( nA > nB )
				return 1;
			else
				return 0;
		}
	}
	if ( bNumeric || ( IsNumber( sA ) && IsNumber( sB ) ) )
		{
		double nA = 0, nB = 0;

			if ( *sA == '(' || *sA == 'Q' )
				_stscanf( sA+1, _T("%lf"), &nA );
			else
				_stscanf( sA, _T("%lf (%lf)"), &nA, &nA );

			if ( *sB == '(' || *sB == 'Q' )
				_stscanf( sB+1, _T("%lf"), &nB );
			else
				_stscanf( sB, _T("%lf (%lf)"), &nB, &nB );

			if ( _tcsstr( sA, _T(" K") ) ) nA *= 1024;
			if ( _tcsstr( sA, _T(" M") ) ) nA *= 1024*1024;
			if ( _tcsstr( sA, _T(" G") ) ) nA *= 1024*1024*1024;
			if ( _tcsstr( sA, _T(" T") ) ) nA *= 1099511627776.0f;

			if ( _tcsstr( sB, _T(" K") ) ) nB *= 1024;
			if ( _tcsstr( sB, _T(" M") ) ) nB *= 1024*1024;
			if ( _tcsstr( sB, _T(" G") ) ) nB *= 1024*1024*1024;
			if ( _tcsstr( sB, _T(" T") ) ) nB *= 1099511627776.0f;

		if ( nA < nB )
			return -1;
		else if ( nA > nB )
			return 1;
		else
			return 0;
	}
	else
	{
		return _tcsicoll( sA, sB );
	}
}

BOOL CLiveList::IsNumber(LPCTSTR pszString)
{
	if ( ! *pszString ) return FALSE;

	// TODO: Is this the best way to do this?
	if ( *pszString == '(' && _tcsstr( pszString, _T(" source") ) != NULL ) return TRUE;
	if ( *pszString == 'Q' && _istdigit( pszString[1] ) ) return TRUE;

	BOOL bSpace = FALSE;
	int32_t nNonDigit = 0;

	for ( ; *pszString ; pszString++ )
	{
		if ( _istdigit( *pszString ) || *pszString == '.' )
		{
			// if ( bSpace ) return FALSE;
		}
		else if ( *pszString == ' ' )
		{
			if ( bSpace ) return FALSE;
			bSpace = TRUE;
		}
		else if ( *pszString == 'k' && ( ! pszString[1] || pszString[1] == '~' ) )
		{
			// Allows ###k and ###k~
			return TRUE;
		}
		else if ( *pszString == '(' || *pszString == ')' )
		{
		}
		else
		{
			if ( ! bSpace ) return FALSE;
			if ( ++nNonDigit > 4 ) return FALSE;
		}
	}

	return TRUE;
}
