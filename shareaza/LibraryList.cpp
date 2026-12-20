#include "StdAfx.h"
#include "Shareaza.h"
#include "LiveList.h"
#include "Library.h"
#include "LibraryList.h"
#include "SharedFile.h"
#include "SharedFolder.h"

//////////////////////////////////////////////////////////////////////
// CLibraryListItem

CLibraryListItem::CLibraryListItem() :
	Type( CLibraryListItem::Empty ),
	pLibraryFolder( NULL )
{
}

CLibraryListItem::CLibraryListItem(uint32_t val) :
	Type ( CLibraryListItem::LibraryFile ),
	dwLibraryFile ( val )
{
	assert( val > 0 && val < 0x00100000 );
}

CLibraryListItem::CLibraryListItem(const CLibraryFile* val) :
	Type( CLibraryListItem::LibraryFile ),
	dwLibraryFile( val->m_nIndex )
{
	assert( (val) != NULL );
}

CLibraryListItem::CLibraryListItem(CLibraryFolder* val) :
	Type( CLibraryListItem::LibraryFolder ),
	pLibraryFolder( val )
{
}

CLibraryListItem::CLibraryListItem(const CLibraryListItem& val) :
	Type( val.Type ),
	pLibraryFolder( val.pLibraryFolder )
{
}

CLibraryListItem::operator uint32_t () const
{
	assert( Type == CLibraryListItem::LibraryFile );
	if ( Type == CLibraryListItem::LibraryFile )
		return dwLibraryFile;
	return 0;		// error happened
}

CLibraryListItem::operator CLibraryFile* () const
{
	assert( Type == CLibraryListItem::LibraryFile );
	if ( Type == CLibraryListItem::LibraryFile )
		return Library.LookupFile( dwLibraryFile );
	return 0;		// file was removed or error happened
}

CLibraryListItem::operator CLibraryFolder* () const
{
	assert( Type == CLibraryListItem::LibraryFolder );
	if ( Type == CLibraryListItem::LibraryFolder )
		return pLibraryFolder;
	return NULL;	// error happened
}

bool CLibraryListItem::operator == (const CLibraryListItem& val) const
{
	if ( Type == val.Type )
	{
		switch ( Type )
		{
		case CLibraryListItem::Empty:
			// Both Empty
			return TRUE;
		
		case CLibraryListItem::LibraryFile:
			// Same file library number
			return dwLibraryFile == val.dwLibraryFile;
		
		case CLibraryListItem::LibraryFolder:
			// Same object or...
			return ( pLibraryFolder == val.pLibraryFolder ) ||
				// Same path
				( pLibraryFolder->m_sPath == val.pLibraryFolder->m_sPath );
		}
	}
	return false;
}

bool CLibraryListItem::operator != (const CLibraryListItem& val) const
{
	return ! ( *this == val );
}

CLibraryListItem& CLibraryListItem::operator = (const CLibraryListItem& val)
{
	Type = val.Type;
	pLibraryFolder = val.pLibraryFolder;
	return *this;
}

//////////////////////////////////////////////////////////////////////
// CLibraryList


CLibraryList::CLibraryList()
{
	m_dwRef = 0;
}

CLibraryList::~CLibraryList()
{
}

//////////////////////////////////////////////////////////////////////
// CLibraryList file access

CLibraryFile* CLibraryList::GetNextFile(POSITION& pos)
{
	assert( pos != NULL );
	return GetNext( pos );
}

//////////////////////////////////////////////////////////////////////
// CLibraryList list merging

INT_PTR CLibraryList::Merge(const CLibraryList* pList)
{
	assert( pList != NULL );
	if ( pList == NULL )
		return 0;

	POSITION pos = pList->GetHeadPosition();
	while ( pos )
	{
		CheckAndAdd( pList->GetNext( pos ) );
	}

	return GetCount();
}

//////////////////////////////////////////////////////////////////////
