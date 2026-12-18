#include "StdAfx.h"
#include "Shareaza.h"
#include "Library.h"
#include "LibraryFolders.h"
#include "SharedFile.h"
#include "AlbumFolder.h"
#include "Schema.h"
#include "SchemaChild.h"
#include "SchemaCache.h"
#include "XML.h"
#include "Settings.h"


//////////////////////////////////////////////////////////////////////
// CAlbumFolder construction

CAlbumFolder::CAlbumFolder(CAlbumFolder* pParent, LPCTSTR pszSchemaURI, LPCTSTR pszName, BOOL bAutoDelete)
	: m_sSchemaURI		( pszSchemaURI )
	, m_pSchema			( SchemaCache.Get( pszSchemaURI ) )
	, m_pXML			( NULL )
	, m_bExpanded		( pParent == NULL || pParent->m_pParent == NULL )
	, m_bAutoDelete		( bAutoDelete )
	, m_nUpdateCookie	( 0 )
	, m_nSelectCookie	( 0 )
	, m_nListCookie		( 0 )
	, m_pParent			( pParent )
{
	if ( pszName > (LPCTSTR)1 )
	{
		m_sName = pszName;
	}
	else if ( pszName != (LPCTSTR)1 )
	{
		if ( m_pSchema != NULL )
		{
			int nColon = m_pSchema->m_sTitle.Find( ':' );
			if ( nColon >= 0 ) m_sName = m_pSchema->m_sTitle.Mid( nColon + 1 ).Trim();
		}

		if ( m_sName.IsEmpty() ) m_sName = LoadString( IDS_NEW_FOLDER );
	}

	RenewGUID();
}

CAlbumFolder::~CAlbumFolder()
{
	Clear();
}

void CAlbumFolder::RenewGUID()
{
	ShareazaCreateGuid( reinterpret_cast< GUID* > ( &*m_oGUID.begin() ) );
	m_oGUID.validate();
}

//////////////////////////////////////////////////////////////////////
// CAlbumFolder folder list

void CAlbumFolder::AddFolder(CAlbumFolder* pFolder)
{
	ASSUME_LOCK( Library.m_pSection );

	ASSERT( pFolder->m_pParent == this );

	if ( std::find( m_pFolders.begin(), m_pFolders.end(), pFolder ) != m_pFolders.end() )
		// Already added
		return;

	// Change album GUID to avoid duplicates
	pFolder->RenewGUID();

	m_pFolders.push_back( pFolder );

	m_nUpdateCookie++;
}

CAlbumFolder* CAlbumFolder::AddFolder(LPCTSTR pszSchemaURI, LPCTSTR pszName, BOOL bAutoDelete)
{
	ASSUME_LOCK( Library.m_pSection );

	if ( pszSchemaURI == NULL && m_pSchema != NULL )
	{
		pszSchemaURI = m_pSchema->GetContainedURI( CSchema::stFolder );
	}

	if ( pszSchemaURI == NULL ) pszSchemaURI = CSchema::uriFolder;

	CAlbumFolder* pFolder = new CAlbumFolder( this, pszSchemaURI, pszName, bAutoDelete );

	m_pFolders.push_back( pFolder );

	m_nUpdateCookie++;

	return pFolder;
}

DWORD CAlbumFolder::GetFolderCount() const
{
	ASSUME_LOCK( Library.m_pSection );

	return (DWORD)m_pFolders.size();
}

POSITION CAlbumFolder::GetFolderIterator() const
{
	ASSUME_LOCK( Library.m_pSection );

	if ( m_pFolders.empty() ) return NULL;
	auto pIt = new CListCompat<CAlbumFolder*>::const_iterator( m_pFolders.begin() );
	return (POSITION)pIt;
}

CAlbumFolder* CAlbumFolder::GetNextFolder(POSITION& pos) const
{
	ASSUME_LOCK( Library.m_pSection );

	auto pIt = (CListCompat<CAlbumFolder*>::const_iterator*)pos;
	CAlbumFolder* pFolder = *(*pIt);
	++(*pIt);
	if ( *pIt == m_pFolders.end() )
	{
		delete pIt;
		pos = NULL;
	}
	return pFolder;
}

CAlbumFolder* CAlbumFolder::GetParent() const
{
	ASSUME_LOCK( Library.m_pSection );

	return m_pParent;
}

CAlbumFolder* CAlbumFolder::GetFolder(LPCTSTR pszName) const
{
	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		CAlbumFolder* pCheck = GetNextFolder( pos );
		if ( pCheck->m_sName.CompareNoCase( pszName ) == 0 ) return pCheck;
	}

	return NULL;
}

CAlbumFolder* CAlbumFolder::GetFolderByURI(LPCTSTR pszURI) const
{
	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		CAlbumFolder* pCheck = GetNextFolder( pos );
		if ( pCheck->m_pSchema != NULL &&
			 pCheck->m_pSchema->CheckURI( pszURI ) ) return pCheck;
	}

	return NULL;
}

BOOL CAlbumFolder::CheckFolder(CAlbumFolder* pFolder, BOOL bRecursive) const
{
	if ( this == pFolder ) return TRUE;
	if ( *this == *pFolder ) return TRUE;
	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		CAlbumFolder* pCheck = GetNextFolder( pos );
		if ( pCheck == pFolder ) return TRUE;
		if ( *pCheck == *pFolder ) return TRUE;
		if ( bRecursive && pCheck->CheckFolder( pFolder, TRUE ) ) return TRUE;
	}

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CAlbumFolder search for objects

CAlbumFolder* CAlbumFolder::GetTarget(CSchemaMemberPtr pMember, LPCTSTR pszValue) const
{
	if ( pMember->IsEqual( m_pSchema ) )
	{
		if ( pszValue == NULL )
		{
			return (CAlbumFolder*)this;
		}
		else if ( m_pXML != NULL )
		{
			CString strValue = pMember->GetValueFrom( m_pXML, NULL, TRUE );
			CXMLNode::UniformString( strValue );
			if ( strValue.CompareNoCase( pszValue ) == 0 ) return (CAlbumFolder*)this;
		}
	}

	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		CAlbumFolder* pCheck	= GetNextFolder( pos );
		CAlbumFolder* pResult	= pCheck->GetTarget( pMember, pszValue );
		if ( pResult ) return pResult;
	}

	return NULL;
}

CAlbumFolder* CAlbumFolder::FindFolder(const Hashes::Guid& oGUID)
{
	ASSUME_LOCK( Library.m_pSection );

	if ( m_oGUID == oGUID )
	{
		// Its me!
		return this;
	}

	// Find between childrens
	for ( auto it = m_pFolders.begin() ; it != m_pFolders.end() ; ++it )
	{
		CAlbumFolder* pTemp = (*it)->FindFolder( oGUID );
		if ( pTemp )
		{
			// Found
			return pTemp;
		}
	}
	return NULL;
}

bool CAlbumFolder::OnFolderDelete(CAlbumFolder* pFolder)
{
	ASSUME_LOCK( Library.m_pSection );

	ASSERT( pFolder->m_pParent == this );
	pFolder->m_pParent = NULL;

	// Find by pointer (direct)
	auto itFolder = std::find( m_pFolders.begin(), m_pFolders.end(), pFolder );
	if ( itFolder != m_pFolders.end() )
		m_pFolders.erase( itFolder );
	else
		return false;

	ASSERT( ! LibraryFolders.CheckAlbum( pFolder ) ) ;

	Library.Update();
	m_nUpdateCookie++;
	Delete( TRUE );
	return true;
}

//////////////////////////////////////////////////////////////////////
// CAlbumFolder file list

void CAlbumFolder::AddFile(CLibraryFile* pFile)
{
	ASSUME_LOCK( Library.m_pSection );

	ASSERT_VALID( pFile );

	if ( pFile == NULL ) return;

	if ( std::find( m_pFiles.begin(), m_pFiles.end(), pFile ) != m_pFiles.end() ) return;

	m_pFiles.push_back( pFile );

	m_nUpdateCookie++;
	Library.Update();
}

POSITION CAlbumFolder::GetFileIterator() const
{
	ASSUME_LOCK( Library.m_pSection );

	if ( m_pFiles.empty() ) return NULL;
	auto pIt = new CListCompat<CLibraryFile*>::const_iterator( m_pFiles.begin() );
	return (POSITION)pIt;
}

CLibraryFile* CAlbumFolder::GetNextFile(POSITION& pos) const
{
	ASSUME_LOCK( Library.m_pSection );

	auto pIt = (CListCompat<CLibraryFile*>::const_iterator*)pos;
	CLibraryFile* pFile = *(*pIt);
	++(*pIt);
	if ( *pIt == m_pFiles.end() )
	{
		delete pIt;
		pos = NULL;
	}
	return pFile;
}

DWORD CAlbumFolder::GetFileCount(BOOL bRecursive) const
{
	ASSUME_LOCK( Library.m_pSection );

	DWORD nCount = (DWORD)m_pFiles.size();

	if ( bRecursive )
	{
		for ( POSITION pos = GetFolderIterator() ; pos ; )
		{
			const CAlbumFolder* pFolder = GetNextFolder( pos );
			nCount += pFolder->GetFileCount( bRecursive );
		}
	}

	return nCount;
}

QWORD CAlbumFolder::GetFileVolume(BOOL bRecursive) const
{
	if ( CheckURI( m_sSchemaURI, CSchema::uriGhostFolder ) )
		// Skip ghost folder files
		return 0;

	QWORD nVolume = 0;

	for ( POSITION pos = GetFileIterator() ; pos ; )
	{
		const CLibraryFile* pFile = GetNextFile( pos );
		nVolume += pFile->m_nSize;
	}

	if ( bRecursive )
	{
		for ( POSITION pos = GetFolderIterator() ; pos ; )
		{
			const CAlbumFolder* pFolder = GetNextFolder( pos );
			nVolume += pFolder->GetFileVolume( bRecursive );
		}
	}

	return nVolume;
}

DWORD CAlbumFolder::GetSharedCount(BOOL bRecursive) const
{
	ASSUME_LOCK( Library.m_pSection );

	if ( CheckURI( m_sSchemaURI, CSchema::uriGhostFolder ) )
		// Skip ghost folder files
		return 0;

	DWORD nCount = 0;

	for ( POSITION pos = GetFileIterator() ; pos ; )
	{
		const CLibraryFile* pFile = GetNextFile( pos );
		if ( pFile->IsShared() ) nCount++;
	}

	if ( bRecursive )
	{
		for ( POSITION pos = GetFolderIterator() ; pos ; )
		{
			const CAlbumFolder* pFolder = GetNextFolder( pos );
			nCount += pFolder->GetSharedCount( bRecursive );
		}
	}

	return nCount;
}

void CAlbumFolder::RemoveFile(CLibraryFile* pFile)
{
	ASSUME_LOCK( Library.m_pSection );
	ASSERT_VALID( pFile );

	auto itFile = std::find( m_pFiles.begin(), m_pFiles.end(), pFile );
	if ( itFile != m_pFiles.end() )
	{
		m_pFiles.erase( itFile );
		m_nUpdateCookie++;
		Library.Update();
		Delete( TRUE );
	}
}

void CAlbumFolder::OnFileDelete(CLibraryFile* pFile, BOOL bDeleteGhost)
{
	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		GetNextFolder( pos )->OnFileDelete( pFile, bDeleteGhost );
	}

	if ( ! bDeleteGhost && CheckURI( m_sSchemaURI, CSchema::uriGhostFolder ) )
	{
		m_nUpdateCookie++;
		Library.Update();
		return;
	}

	RemoveFile( pFile );
}

const CAlbumFolder* CAlbumFolder::FindFile(const CLibraryFile* pFile) const
{
	ASSUME_LOCK( Library.m_pSection );

	if ( std::find( m_pFiles.begin(), m_pFiles.end(), const_cast< CLibraryFile* >( pFile ) ) != m_pFiles.end() )
		return this;

	POSITION pos = GetFolderIterator();
	const CAlbumFolder* pFirst = pos ? GetNextFolder( pos ) : NULL;

	if ( GetFolderCount() > 1 )
	{
		while ( pos )
		{
			const CAlbumFolder* pFolder = GetNextFolder( pos )->FindFile( pFile );
			if ( pFolder != NULL ) return pFolder;
		}
	}

	if ( pFirst != NULL )
	{
		const CAlbumFolder* pFolder = pFirst->FindFile( pFile );
		if ( pFolder != NULL ) return pFolder;
	}

	return NULL;
}

int CAlbumFolder::GetFileList(CLibraryList* pList, BOOL bRecursive) const
{
	ASSUME_LOCK( Library.m_pSection );

	int nCount = 0;

	for ( POSITION pos = GetFileIterator() ; pos ; )
	{
		pList->CheckAndAdd( GetNextFile( pos ) );
		nCount++;
	}

	if ( bRecursive )
	{
		for ( POSITION pos = GetFolderIterator() ; pos ; )
		{
			GetNextFolder( pos )->GetFileList( pList, bRecursive );
		}
	}

	return nCount;
}

//////////////////////////////////////////////////////////////////////
// CAlbumFolder clear

void CAlbumFolder::Delete(BOOL bIfEmpty)
{
	if ( m_pParent == NULL ) return;

	if ( bIfEmpty )
	{
		if ( ! m_bAutoDelete ) return;
		if ( GetFolderCount() ) return;
		if ( GetFileCount() ) return;
	}

	m_pParent->OnFolderDelete( this );

	delete this;
}

//////////////////////////////////////////////////////////////////////
// CAlbumFolder metadata

BOOL CAlbumFolder::SetMetadata(CXMLElement* pXML)
{
	m_nUpdateCookie++;
	Library.Update();

	if ( m_pXML != NULL )
	{
		delete m_pXML;
		m_pXML		= NULL;
		m_pSchema	= NULL;
		m_sSchemaURI.Empty();
	}

	if ( pXML == NULL ) return TRUE;

	m_sSchemaURI	= pXML->GetAttributeValue( CXMLAttribute::schemaName );
	m_pSchema		= SchemaCache.Get( m_sSchemaURI );
	m_pXML			= pXML->GetFirstElement();

	if ( m_pSchema == NULL || m_pXML == NULL )
	{
		m_pXML		= NULL;
		m_pSchema	= NULL;
		m_sSchemaURI.Empty();
		return FALSE;
	}

	m_pXML->Detach();

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CAlbumFolder metadata synchronization

BOOL CAlbumFolder::MetaFromFile(CLibraryFile* pFile)
{
	if ( m_pSchema == NULL || pFile->m_pMetadata == NULL ) return FALSE;

	CSchemaChildPtr pChild = m_pSchema->GetContained( pFile->m_pSchema->GetURI() );
	if ( pChild == NULL ) return FALSE;

	if ( m_pXML == NULL ) m_pXML = new CXMLElement( NULL, m_pSchema->m_sSingular );

	pChild->MemberCopy( m_pXML, pFile->m_pMetadata );

	m_nUpdateCookie++;
	Library.Update();

	return TRUE;
}

BOOL CAlbumFolder::MetaToFiles(BOOL bAggressive)
{
	if ( m_pSchema == NULL || m_pXML == NULL ) return FALSE;

	for ( POSITION pos = GetFileIterator() ; pos ; )
	{
		CLibraryFile* pFile = GetNextFile( pos );

		if ( pFile->m_pMetadata && pFile->m_pSchema )
		{
			if ( CSchemaChildPtr pChild = m_pSchema->GetContained( pFile->m_pSchema->GetURI() ) )
			{
				CXMLElement* pXML = pFile->m_pMetadata->Clone();

				if ( pChild->MemberCopy( m_pXML, pXML, TRUE, bAggressive ) )
				{
					CXMLElement* pRoot = pFile->m_pSchema->Instantiate( TRUE );
					pRoot->AddElement( pXML );
					pFile->SetMetadata( pRoot );
					delete pRoot;
				}
				else
				{
					delete pXML;
				}
			}
		}
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CAlbumFolder select the best view

CString CAlbumFolder::GetBestView() const
{
	if ( m_sBestView.GetLength() > 0 ) return m_sBestView;

	if ( m_pSchema != NULL && m_pSchema->m_sLibraryView.GetLength() > 0 )
		return m_pSchema->m_sLibraryView;

	return CString();
}

//////////////////////////////////////////////////////////////////////
// CAlbumFolder organizing

BOOL CAlbumFolder::OrganiseFile(CLibraryFile* pFile)
{
	BOOL bResult = FALSE;

	if ( ! pFile->IsAvailable() )
	{
		if ( CheckURI( m_sSchemaURI, CSchema::uriGhostFolder ) )
		{
			AddFile( pFile );
			return TRUE;
		}
		for ( POSITION pos = GetFolderIterator() ; pos ; )
		{
			bResult |= GetNextFolder( pos )->OrganiseFile( pFile );
		}
		return bResult;
	}

	if ( CheckURI( m_sSchemaURI, CSchema::uriAllFiles ) )
	{
		AddFile( pFile );
		return TRUE;
	}

	if ( pFile->m_pMetadata == NULL && m_pParent != NULL )
		return FALSE;

	if ( CheckURI( m_sSchemaURI, CSchema::uriMusicRoot ) )
	{
		if ( ! pFile->IsSchemaURI( CSchema::uriAudio ) ) return FALSE;
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriMusicAlbumCollection ) )
	{
		if ( ! pFile->m_pMetadata || ! pFile->IsSchemaURI( CSchema::uriAudio ) ) return FALSE;

		CString strAlbum = pFile->m_pMetadata->GetAttributeValue( _T("album") );
		CXMLNode::UniformString( strAlbum );

		if ( strAlbum.IsEmpty() ) return FALSE;
		if ( _tcsicmp( strAlbum, _T("tba") ) == 0 ) return FALSE;
		if ( _tcsicmp( strAlbum, _T("na") ) == 0 ) return FALSE;
		if ( _tcsicmp( strAlbum, _T("n/a") ) == 0 ) return FALSE;
		if ( _tcsicmp( strAlbum, _T("none") ) == 0 ) return FALSE;
		if ( _tcsicmp( strAlbum, _T("empty") ) == 0 ) return FALSE;
		if ( _tcsicmp( strAlbum, _T("unknown") ) == 0 ) return FALSE;
		if ( _tcsistr( strAlbum, _T("uploaded by") ) ) return FALSE;
		if ( _tcsistr( strAlbum, _T("ripped by") ) ) return FALSE;
		if ( _tcsistr( strAlbum, _T("downloaded") ) ) return FALSE;
		if ( _tcsistr( strAlbum, _T("http") ) ) return FALSE;
		if ( _tcsistr( strAlbum, _T("mp3") ) ) return FALSE;
		if ( _tcsistr( strAlbum, _T("www.mp3sfinder.com") ) ) return FALSE;
		if ( _tcsistr( strAlbum, _T("single") ) ) strAlbum = _T("Singles");

		for ( POSITION pos = GetFolderIterator() ; pos ; )
		{
			CAlbumFolder* pAlbum = GetNextFolder( pos );

			if ( pAlbum->m_sName.CompareNoCase( strAlbum ) == 0 )
			{
				bResult = pAlbum->OrganiseFile( pFile );
			}
			else if ( pAlbum->m_bAutoDelete )
			{
				pAlbum->RemoveFile( pFile );
			}
		}

		if ( bResult ) return TRUE;

		CAlbumFolder* pAlbum = AddFolder( CSchema::uriMusicAlbum, strAlbum, TRUE );

		return pAlbum->OrganiseFile( pFile );
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriMusicAlbum ) )
	{
		if ( ! pFile->m_pMetadata || ! pFile->IsSchemaURI( CSchema::uriAudio ) ) return FALSE;

		CString strAlbum = pFile->m_pMetadata->GetAttributeValue( _T("album") );
		CXMLNode::UniformString( strAlbum );
		if ( _tcsistr( strAlbum, _T("single") ) ) strAlbum = _T("Singles");
		if ( strAlbum.CompareNoCase( m_sName ) ) return FALSE;

		AddFile( pFile );

		//if ( _tcsistr( m_sName, _T("soundtrack") ) != NULL ||
		//	 _tcsistr( m_sName, _T("ost") ) != NULL )
		//{
		//	// TODO: Scrap artist specific info !
		//	MetaFromFile( pFile );
		//}
		//else
		//{
			MetaFromFile( pFile );
		//}

		return TRUE;
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriMusicArtistCollection ) )
	{
		if ( ! pFile->m_pMetadata || ! pFile->IsSchemaURI( CSchema::uriAudio ) ) return FALSE;

		CString strArtist = pFile->m_pMetadata->GetAttributeValue( _T("artist") );
		CXMLNode::UniformString( strArtist );

		strArtist.Replace( _T(" (www.mp3sfinder.com)"), _T("") );
		if ( strArtist.IsEmpty() ) return FALSE;

		for ( POSITION pos = GetFolderIterator() ; pos ; )
		{
			CAlbumFolder* pAlbum = GetNextFolder( pos );

			if ( pAlbum->m_sName.CompareNoCase( strArtist ) == 0 )
			{
				bResult = pAlbum->OrganiseFile( pFile );
			}
			else if ( pAlbum->m_bAutoDelete )
			{
				pAlbum->RemoveFile( pFile );
			}
		}

		if ( bResult ) return TRUE;

		CAlbumFolder* pAlbum = AddFolder( CSchema::uriMusicArtist, strArtist, TRUE );

		return pAlbum->OrganiseFile( pFile );
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriMusicArtist ) )
	{
		if ( ! pFile->m_pMetadata || ! pFile->IsSchemaURI( CSchema::uriAudio ) ) return FALSE;

		CString strArtist = pFile->m_pMetadata->GetAttributeValue( _T("artist") );
		CXMLNode::UniformString( strArtist );
		if ( strArtist.CompareNoCase( m_sName ) ) return FALSE;

		AddFile( pFile );
		MetaFromFile( pFile );

		return TRUE;
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriMusicGenreCollection ) )
	{
		if ( ! pFile->m_pMetadata || ! pFile->IsSchemaURI( CSchema::uriAudio ) ) return FALSE;

		CString strGenre = pFile->m_pMetadata->GetAttributeValue( _T("genre") );
		if ( strGenre.IsEmpty() ) return FALSE;

		for ( POSITION pos = GetFolderIterator() ; pos ; )
		{
			CAlbumFolder* pAlbum = GetNextFolder( pos );

			if ( pAlbum->m_sName.CompareNoCase( strGenre ) == 0 )
			{
				bResult = pAlbum->OrganiseFile( pFile );
			}
			else if ( pAlbum->m_bAutoDelete )
			{
				pAlbum->RemoveFile( pFile );
			}
		}

		if ( bResult ) return TRUE;

		CAlbumFolder* pAlbum = AddFolder( CSchema::uriMusicGenre, strGenre, TRUE );

		return pAlbum->OrganiseFile( pFile );
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriMusicGenre ) )
	{
		if ( ! pFile->m_pMetadata || ! pFile->IsSchemaURI( CSchema::uriAudio ) ) return FALSE;

		CString strGenre = pFile->m_pMetadata->GetAttributeValue( _T("genre") );
		if ( strGenre.CompareNoCase( m_sName ) ) return FALSE;

		AddFile( pFile );
		MetaFromFile( pFile );

		return TRUE;
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriMusicAll ) )
	{
		if ( ! pFile->IsSchemaURI( CSchema::uriAudio ) ) return FALSE;
		AddFile( pFile );
		return TRUE;
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriVideoRoot ) )
	{
		if ( ! pFile->IsSchemaURI( CSchema::uriVideo ) ) return FALSE;
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriVideoSeriesCollection ) )
	{
		if ( ! pFile->m_pMetadata || ! pFile->IsSchemaURI( CSchema::uriVideo ) ) return FALSE;

		CString strSeries = pFile->m_pMetadata->GetAttributeValue( _T("series") );
		CXMLNode::UniformString( strSeries );
		if ( strSeries.IsEmpty() )
		{
			CString sFileName = (LPCTSTR)pFile->m_sName;
			CXMLNode::UniformString( sFileName );

			std::vector<std::wstring> results;
			
			LPTSTR szResults = NULL;
			size_t nCount = RegExp::Split( _T("(.*)(\\bse?a?s?o?n?)\\s*([0-9]+)\\s*(ep?i?s?o?d?e?)\\s*([0-9]+)[^0-9]+.*"),
				sFileName, &szResults );
			LPCTSTR p = szResults;
			for ( size_t i = 0; i < nCount; ++i )
			{
				results.push_back( p );
				p += lstrlen( p ) + 1;
			}
			GlobalFree( szResults );

			if ( nCount >= 6 )
			{
				LPCTSTR szSeason = _tcsistr( L"season", results[2].c_str() );
				LPCTSTR szEpisode = _tcsistr( L"episode", results[4].c_str() );
				if ( szSeason && szEpisode &&
					_tcsicmp( szSeason, L"season" ) == 0 &&
					_tcsicmp( szEpisode, L"episode" ) == 0 )
				{
					std::vector<std::wstring>::iterator it =
						std::find( results.begin(), results.end(), results[2].c_str() );
					results.erase( it );
					it = std::find( results.begin(), results.end(), results[3].c_str() );
					results.erase( it );
					nCount -= 2;
				}
				else
					nCount = 0;
			}
			else
				nCount = 0;

			if ( nCount < 4 && Settings.Library.SmartSeriesDetection )
			{
				nCount = RegExp::Split( _T("(.*[^0-9]+\\b)([0-9]+)\\s*[xX]\\s*([0-9]+)[^0-9]+.*"),
					sFileName, &szResults );
				p = szResults;
				for ( size_t i = 0; i < nCount; ++i )
				{
					results.push_back( p );
					p += lstrlen( p ) + 1;
				}
				GlobalFree( szResults );
			}

			if ( nCount >= 4 )
			{
				strSeries = results[1].c_str();
				strSeries.TrimRight( L"- " );

				if ( strSeries.IsEmpty() )
					// Bad detection
					return FALSE;

				TCHAR cLast = strSeries.GetAt( strSeries.GetLength() - 1 );
				if ( cLast == _T('[') || cLast == _T('(') || cLast == _T('{') )
					// Bad detection
					return FALSE;

				int nSeriesNumber = _tstoi( results[2].c_str() );
				int nEpisodeNumber = _tstoi( results[3].c_str() );
				if ( nSeriesNumber < 0 || nSeriesNumber > 200 || nEpisodeNumber < 0 || nEpisodeNumber > 400 )
					// Bad detection
					return FALSE;

				// Capitalize first letter
				strSeries = strSeries.Left( 1 ).MakeUpper() + strSeries.Mid( 1 );

				pFile->m_pMetadata->AddAttribute( _T("series"), strSeries );

				CXMLAttribute* pAttribute = pFile->m_pMetadata->GetAttribute( _T("seriesnumber") );
				if ( pAttribute == NULL )
				{
					pFile->m_pMetadata->AddAttribute( _T("seriesnumber"), results[2].c_str() );
				}

				pAttribute = pFile->m_pMetadata->GetAttribute( _T("episodenumber") );
				if ( pAttribute == NULL )
				{
					pFile->m_pMetadata->AddAttribute( _T("episodenumber"), results[3].c_str() );
				}
			}
			else
			{
				return FALSE;
			}
		}

		for ( POSITION pos = GetFolderIterator() ; pos ; )
		{
			CAlbumFolder* pAlbum = GetNextFolder( pos );

			if ( pAlbum->m_sName.CompareNoCase( strSeries ) == 0 )
			{
				bResult = pAlbum->OrganiseFile( pFile );
			}
			else if ( pAlbum->m_bAutoDelete )
			{
				pAlbum->RemoveFile( pFile );
			}
		}

		if ( bResult ) return TRUE;

		CAlbumFolder* pAlbum = AddFolder( CSchema::uriVideoSeries, strSeries, TRUE );

		return pAlbum->OrganiseFile( pFile );
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriVideoSeries ) )
	{
		if ( ! pFile->m_pMetadata || ! pFile->IsSchemaURI( CSchema::uriVideo ) ) return FALSE;

		CString strSeries = pFile->m_pMetadata->GetAttributeValue( _T("series") );
		CXMLNode::UniformString( strSeries );
		if ( strSeries.CompareNoCase( m_sName ) ) return FALSE;

		AddFile( pFile );
		MetaFromFile( pFile );

		return TRUE;
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriVideoFilmCollection ) )
	{
		if ( ! pFile->m_pMetadata || ! pFile->IsSchemaURI( CSchema::uriVideo ) ) return FALSE;

		CString strType = pFile->m_pMetadata->GetAttributeValue( _T("type") );
		if ( strType.CompareNoCase( _T("film") ) ) return FALSE;

		CString strTitle = pFile->m_pMetadata->GetAttributeValue( _T("title") );
		CXMLNode::UniformString( strTitle );
		if ( strTitle.IsEmpty() ) return FALSE;

		for ( POSITION pos = GetFolderIterator() ; pos ; )
		{
			CAlbumFolder* pAlbum = GetNextFolder( pos );

			if ( pAlbum->m_sName.CompareNoCase( strTitle ) == 0 )
			{
				bResult = pAlbum->OrganiseFile( pFile );
			}
			else if ( pAlbum->m_bAutoDelete )
			{
				pAlbum->RemoveFile( pFile );
			}
		}

		if ( bResult ) return TRUE;

		CAlbumFolder* pAlbum = AddFolder( CSchema::uriVideoFilm, strTitle, TRUE );

		return pAlbum->OrganiseFile( pFile );
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriVideoFilm ) )
	{
		if ( ! pFile->m_pMetadata || ! pFile->IsSchemaURI( CSchema::uriVideo ) ) return FALSE;

		CString strType = pFile->m_pMetadata->GetAttributeValue( _T("type") );
		if ( strType.CompareNoCase( _T("film") ) ) return FALSE;

		CString strTitle = pFile->m_pMetadata->GetAttributeValue( _T("title") );
		CXMLNode::UniformString( strTitle );
		if ( strTitle.CompareNoCase( m_sName ) ) return FALSE;

		AddFile( pFile );
		MetaFromFile( pFile );

		return TRUE;
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriVideoMusicCollection ) )
	{
		if ( ! pFile->m_pMetadata || ! pFile->IsSchemaURI( CSchema::uriVideo ) ) return FALSE;

		CString strType = pFile->m_pMetadata->GetAttributeValue( _T("type") );
		if ( strType.CompareNoCase( _T("music video") ) ) return FALSE;

		AddFile( pFile );

		return TRUE;
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriVideoAll ) )
	{
		if ( ! pFile->IsSchemaURI( CSchema::uriVideo ) ) return FALSE;
		AddFile( pFile );
		return TRUE;
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriImageRoot ) )
	{
		if ( ! pFile->IsSchemaURI( CSchema::uriImage ) ) return FALSE;
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriImageAll ) )
	{
		if ( ! pFile->IsSchemaURI( CSchema::uriImage ) ) return FALSE;
		AddFile( pFile );
		return TRUE;
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriApplicationRoot ) )
	{
		if ( ! pFile->IsSchemaURI( CSchema::uriApplication ) ) return FALSE;
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriApplicationAll ) )
	{
		if ( ! pFile->IsSchemaURI( CSchema::uriApplication ) ) return FALSE;
		AddFile( pFile );
		return TRUE;
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriBookRoot ) )
	{
		if ( ! pFile->IsSchemaURI( CSchema::uriBook ) ) return FALSE;
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriBookAll ) )
	{
		if ( ! pFile->IsSchemaURI( CSchema::uriBook ) ) return FALSE;
		AddFile( pFile );
		return TRUE;
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriDocumentRoot ) )
	{
		if ( ! pFile->IsSchemaURI( CSchema::uriDocument ) &&
			 ! pFile->IsSchemaURI( CSchema::uriSpreadsheet ) &&
			 ! pFile->IsSchemaURI( CSchema::uriPresentation ) ) return FALSE;
	}
	else if ( CheckURI( m_sSchemaURI, CSchema::uriDocumentAll ) )
	{
		if ( ! pFile->IsSchemaURI( CSchema::uriDocument ) &&
			 ! pFile->IsSchemaURI( CSchema::uriSpreadsheet ) &&
			 ! pFile->IsSchemaURI( CSchema::uriPresentation ) ) return FALSE;
		AddFile( pFile );
		return TRUE;
	}

	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		bResult |= GetNextFolder( pos )->OrganiseFile( pFile );
	}

	return bResult;
}

//////////////////////////////////////////////////////////////////////
// CAlbumFolder serialize

void CAlbumFolder::Serialize(CArchive& ar, int nVersion)
{
	ASSUME_LOCK( Library.m_pSection );

	if ( ar.IsStoring() )
	{
		ar << m_sSchemaURI;

		ar.WriteCount( m_pXML != NULL ? 1 : 0 );
		if ( m_pXML ) m_pXML->Serialize( ar );

		SerializeOut( ar, m_oGUID );

		ar << m_sName;
		ar << m_bExpanded;
		ar << m_bAutoDelete;
		ar << m_sBestView;

		ar.WriteCount( GetFolderCount() );

		for ( POSITION pos = GetFolderIterator() ; pos ; )
		{
			CAlbumFolder* pFolder = GetNextFolder( pos );
			pFolder->Serialize( ar, nVersion );
		}

		ar.WriteCount( GetFileCount() );

		for ( POSITION pos = GetFileIterator() ; pos ; )
		{
			CLibraryFile* pFile = GetNextFile( pos );
			ar << pFile->m_nIndex;
		}
	}
	else
	{
		if ( m_pParent != NULL )
		{
			ar >> m_sSchemaURI;
			m_pSchema = SchemaCache.Get( m_sSchemaURI );
		}
		else
		{
			CString str;
			ar >> str;
		}

		if ( ar.ReadCount() )
		{
			ASSERT( m_pXML == NULL );
			m_pXML = new CXMLElement();
			m_pXML->Serialize( ar );
		}

		if ( nVersion >= 19 && nVersion < 31 )
		{
			// 版本 31 移除了 collection 支持；旧归档仍带有 collection SHA1，读取并丢弃以保持流对齐
			Hashes::Sha1Hash oCollSHA1;
			SerializeIn( ar, oCollSHA1, nVersion );
		}

		if ( nVersion >= 24 )
		{
			SerializeIn( ar, m_oGUID, nVersion );
		}

		ar >> m_sName;
		ar >> m_bExpanded;
		ar >> m_bAutoDelete;

		if ( nVersion >= 9 ) ar >> m_sBestView;

		DWORD_PTR nCount = ar.ReadCount();

		while ( nCount-- > 0 )
		{
			auto_ptr< CAlbumFolder > pFolder( new CAlbumFolder( this, NULL, (LPCTSTR)1 ) );
			pFolder->Serialize( ar, nVersion );
			m_pFolders.push_back( pFolder.release() );
		}

		nCount = ar.ReadCount();

		while ( nCount-- > 0 )
		{
			DWORD nIndex;
			ar >> nIndex;

			if ( CLibraryFile* pFile = Library.LookupFile( nIndex ) )
			{
				if ( std::find( m_pFiles.begin(), m_pFiles.end(), pFile ) == m_pFiles.end() )
					m_pFiles.push_back( pFile );
			}
		}
	}
}

bool CAlbumFolder::operator==(const CAlbumFolder& val) const
{
	return ( m_oGUID == val.m_oGUID );
}

//////////////////////////////////////////////////////////////////////
// CAlbumFolder clear

void CAlbumFolder::Clear()
{
	ASSUME_LOCK( Library.m_pSection );

	// 防御性断开：避免递归 delete 子文件夹时
	// 任何路径访问悬空的 m_pSchema / m_pParent
	m_pSchema = NULL;
	m_pParent = NULL;

	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		delete GetNextFolder( pos );
	}

	m_pFolders.clear();
	m_pFiles.clear();

	delete m_pXML;
	m_pXML = NULL;

	m_nUpdateCookie++;
}
