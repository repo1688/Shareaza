#include "StdAfx.h"
#include "TorrentWizard.h"
#include "TorrentBuilder.h"

IMPLEMENT_DYNCREATE(CTorrentBuilder, CWinThread)

BEGIN_MESSAGE_MAP(CTorrentBuilder, CWinThread)
END_MESSAGE_MAP()


/////////////////////////////////////////////////////////////////////////////
// CTorrentBuilder construction

CTorrentBuilder::CTorrentBuilder()
	: m_bActive( FALSE )
	, m_bFinished ( FALSE )
	, m_bAbort( FALSE )
	, m_bPrivate( FALSE )
	, m_nTotalSize( 0 )
	, m_nTotalPos( 0 )
	, m_bSHA1( FALSE )
	, m_bED2K( FALSE )
	, m_bMD5( FALSE )
	, m_bTTH( FALSE )
	, m_pFileSize( NULL )
	, m_pFileSHA1( NULL )
	, m_pFileED2K( NULL )
	, m_pFileMD5( NULL )
	, m_pFileTTH( NULL )
	, m_pPieceSHA1( NULL )
	, m_nPieceSize( 0 )
	, m_nPieceCount( 0 )
	, m_nPiecePos( 0 )
	, m_nPieceUsed( 0 )
	, m_bAutoPieces( TRUE )
	, m_pBuffer( NULL )
	, m_nBuffer( 0 )
{
	m_bAutoDelete = FALSE;
}

CTorrentBuilder::~CTorrentBuilder()
{
	Stop();
}

/////////////////////////////////////////////////////////////////////////////
// CTorrentBuilder setup operations

BOOL CTorrentBuilder::SetName(LPCTSTR pszName)
{
	CSingleLock pLock( &m_pSection, TRUE );
	if ( m_bActive ) return FALSE;
	m_sName = pszName;
	return TRUE;
}

void CTorrentBuilder::SetPieceSize(int32_t nPieceIndex)
{
	CSingleLock pLock( &m_pSection, TRUE );
	if ( nPieceIndex == -1 )
		m_nPieceSize = 0;
	else
		m_nPieceSize = 1 << ( nPieceIndex + 15 );
}

void CTorrentBuilder::Enable(BOOL bSHA1, BOOL bED2K, BOOL bMD5, BOOL  bTTH)
{
	m_bSHA1 = bSHA1;
	m_bED2K = bED2K;
	m_bMD5 = bMD5;
	m_bTTH = bTTH;
}

BOOL CTorrentBuilder::SetOutputFile(LPCTSTR pszPath)
{
	CSingleLock pLock( &m_pSection, TRUE );
	if ( m_bActive ) return FALSE;
	
	m_sOutput = pszPath;
	
	if ( m_sName.IsEmpty() )
	{
		if ( LPCTSTR pszSlash = _tcsrchr( pszPath, '\\' ) )
		{
			m_sName = pszSlash + 1;
			
			int32_t nPos = m_sName.ReverseFind( '.' );
			if ( nPos >= 0 ) m_sName = m_sName.Left( nPos );
			nPos = m_sName.ReverseFind( '.' );
			if ( nPos >= 0 ) m_sName = m_sName.Left( nPos );
		}
	}
	
	return TRUE;
}

BOOL CTorrentBuilder::AddFile(LPCTSTR pszPath)
{
	CSingleLock pLock( &m_pSection, TRUE );
	if ( m_bActive ) return FALSE;
	m_pFiles.push_back( pszPath );
	return TRUE;
}

BOOL CTorrentBuilder::AddTrackerURL(LPCTSTR pszURL)
{
	CSingleLock pLock( &m_pSection, TRUE );
	if ( m_bActive ) return FALSE;
	m_sTracker = pszURL;
	return TRUE;
}

BOOL CTorrentBuilder::SetComment(LPCTSTR pszComment)
{
	CSingleLock pLock( &m_pSection, TRUE );
	if ( m_bActive ) return FALSE;
	m_sComment = pszComment;
	return TRUE;
}

BOOL CTorrentBuilder::SetSource(LPCTSTR pszSource)
{
	CSingleLock pLock( &m_pSection, TRUE );
	if ( m_bActive ) return FALSE;
	m_sSource = pszSource;
	return TRUE;
}

BOOL CTorrentBuilder::SetPrivate(BOOL bPrivate)
{
	CSingleLock pLock( &m_pSection, TRUE );
	if ( m_bActive ) return FALSE;
	m_bPrivate = bPrivate;
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// CTorrentBuilder run operations

BOOL CTorrentBuilder::Start()
{
	if ( m_hThread != NULL ) Stop();
	
	if ( m_sName.IsEmpty() || m_sOutput.IsEmpty() ) return FALSE;
	if ( m_pFiles.size() == 0 ) return FALSE;
	
	m_bActive	= TRUE;
	m_bFinished	= FALSE;
	m_bAbort	= FALSE;
	m_sMessage.Empty();
	
	CreateThread();
	
	return TRUE;
}

void CTorrentBuilder::Stop()
{
	if ( m_hThread == NULL ) return;
	m_bAbort = TRUE;
	
	int32_t nAttempt = 5;
	for ( nAttempt ; nAttempt > 0 ; nAttempt-- )
	{
		uint32_t nCode = 0;
		if ( ! GetExitCodeThread( m_hThread, &nCode ) || nCode != STILL_ACTIVE ) break;
		Sleep( 1000 );
	}
	
	if ( nAttempt <= 0 )
	{
		TerminateThread( m_hThread, 1 );
	}
	
	m_hThread	= NULL;
	m_bActive	= FALSE;
	m_bFinished	= FALSE;
	m_bAbort	= FALSE;

	if ( m_pBuffer != NULL ) {
		delete [] m_pBuffer;
		m_pBuffer = NULL;
	}
}

BOOL CTorrentBuilder::SetPriority(int32_t nPriority)
{
	if ( m_hThread != NULL )
	{
		SetThreadPriority( nPriority );
		return TRUE;
	}
	
	return FALSE;
}

/////////////////////////////////////////////////////////////////////////////
// CTorrentBuilder state operations

BOOL CTorrentBuilder::IsRunning()
{
	CSingleLock pLock( &m_pSection, TRUE );
	return m_bActive;
}

BOOL CTorrentBuilder::IsFinished()
{
	CSingleLock pLock( &m_pSection, TRUE );
	return ! m_bActive && m_bFinished;
}

BOOL CTorrentBuilder::GetTotalProgress(uint32_t& nPosition, uint32_t& nScale)
{
	CSingleLock pLock( &m_pSection, TRUE );
	// if ( ! m_bActive ) return FALSE;
	nPosition	= (uint32_t)( (double)(int64_t)m_nTotalPos / (double)(int64_t)m_nTotalSize * 26000.0f );
	nScale		= (uint32_t)26000;
	return TRUE;
}

BOOL CTorrentBuilder::GetCurrentFile(CString& strFile)
{
	CSingleLock pLock( &m_pSection, TRUE );
	if ( ! m_bActive ) return FALSE;
	strFile = m_sThisFile;
	return TRUE;
}

BOOL CTorrentBuilder::GetMessageString(CString& strMessage)
{
	CSingleLock pLock( &m_pSection, TRUE );
	if ( m_sMessage.IsEmpty() ) return FALSE;
	strMessage = m_sMessage;
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// CTorrentBuilder run

int32_t CTorrentBuilder::Run() 
{
	if ( m_pSection.Lock() )
	{
		m_nTotalSize	= 0;
		m_nTotalPos		= 0;
		m_pFileSize		= NULL;
		m_pFileSHA1		= NULL;
		m_pFileED2K		= NULL;
		m_pFileMD5		= NULL;
		m_pFileTTH		= NULL;
		m_pPieceSHA1	= NULL;
		m_pSection.Unlock();
	}
	
	if ( ScanFiles() && ! m_bAbort )
	{
		if ( ProcessFiles() )
		{
			if ( WriteOutput() )
			{
				m_bFinished = TRUE;
			}
		}
	}
	
	if ( m_pSection.Lock() )
	{
		delete [] m_pPieceSHA1;
		m_pPieceSHA1	= NULL;
		delete [] m_pFileMD5;
		m_pFileMD5		= NULL;
		delete [] m_pFileED2K;
		m_pFileED2K		= NULL;
		delete [] m_pFileTTH;
		m_pFileTTH		= NULL;
		delete [] m_pFileSHA1;
		m_pFileSHA1		= NULL;
		delete [] m_pFileSize;
		m_pFileSize		= NULL;
		
		m_sThisFile.Empty();
		m_bActive = FALSE;
		
		m_pSection.Unlock();
	}
	
	return 0;
}

/////////////////////////////////////////////////////////////////////////////
// CTorrentBuilder run : scan files

BOOL CTorrentBuilder::ScanFiles()
{
	m_pSection.Lock();
	m_nTotalSize = 0;
	if ( m_pBuffer != NULL )
		delete [] m_pBuffer;
	m_sThisFile = _T(" Prescanning files...");
	m_pSection.Unlock();
	
	delete [] m_pFileSize;
	m_pFileSize = new QWORD[ m_pFiles.size() ];
	int32_t nFile = 0;
	
	for ( POSITION pos = m_pFiles.GetHeadPosition() ; pos && ! m_bAbort ; nFile++ )
	{
		CString strFile = m_pFiles.GetNext( pos );
		
		HANDLE hFile = CreateFile( CString( _T("\\\\?\\") ) + strFile, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL );
		
		if ( hFile == INVALID_HANDLE_VALUE )
		{
			m_pSection.Lock();
			CString strFormat;
			strFormat.LoadString( IDS_BUILDER_CANT_OPEN );
			m_sMessage.Format( strFormat, (LPCTSTR)strFile );
			m_bAbort = TRUE;
			m_pSection.Unlock();
			break;
		}
		
		uint32_t nLow, nHigh;
		nLow = GetFileSize( hFile, &nHigh );
		CloseHandle( hFile );
		
		QWORD nSize = ( (QWORD)nHigh << 32 ) + (QWORD)nLow;
		m_pFileSize[ nFile ] = nSize;
		m_nTotalSize += nSize;
	}
	
	m_pSection.Lock();
	m_sThisFile.Empty();

	if ( m_nPieceSize == 0 )
	{
		m_nPieceSize = 1;
		QWORD nCompare = 1 << 20;
		if ( m_nTotalSize <= 512ui64 * nCompare )		// <= 512 MB
			m_nPieceSize <<= 18;	// 256 KB
		else if ( m_nTotalSize <= 1024ui64 * nCompare )	// <= 1 GB
			m_nPieceSize <<= 19;	// 512 KB
		else if ( m_nTotalSize <= 2048ui64 * nCompare )	// <= 2 GB
			m_nPieceSize <<= 20;	// 1 MB
		else
			m_nPieceSize <<= 21;	// 2 MB
	}

	m_nBuffer = m_nPieceSize;
	m_pBuffer = new uint8_t[ m_nBuffer ];
	m_pSection.Unlock();
	
	return m_bAbort == FALSE;
}

/////////////////////////////////////////////////////////////////////////////
// CTorrentBuilder run : process files

BOOL CTorrentBuilder::ProcessFiles()
{
	m_oPieceSHA1.Reset();

	m_nPieceUsed	= 0;
	m_nPiecePos		= 0;
	m_nPieceCount	= (uint32_t)( ( m_nTotalSize + (QWORD)m_nPieceSize - 1 ) / (QWORD)m_nPieceSize );

	
	delete [] m_pPieceSHA1;
	m_pPieceSHA1	= new CSHA[ m_nPieceCount ];

	delete [] m_pFileSHA1;
	m_pFileSHA1 = NULL;
	if ( m_bSHA1 ) m_pFileSHA1	= new CSHA[ m_pFiles.size() ];

	delete [] m_pFileED2K;
	m_pFileED2K = NULL;
	if ( m_bED2K ) m_pFileED2K	= new CED2K[ m_pFiles.size() ];
	
	delete [] m_pFileTTH;
	m_pFileTTH = NULL;
	if ( m_bTTH ) m_pFileTTH	= new CTigerTree[ m_pFiles.size() ];
	
	delete [] m_pFileMD5;
	m_pFileMD5 = NULL;
	if ( m_bMD5 ) m_pFileMD5	= new CMD5[ m_pFiles.size() ];

	int32_t nFile = 0;
	
	for ( POSITION pos = m_pFiles.GetHeadPosition() ; pos && ! m_bAbort ; nFile++ )
	{
		CString strFile = m_pFiles.GetNext( pos );

		if ( ! ProcessFile( nFile, strFile ) )
		{
			if ( m_bAbort ) break;
			m_pSection.Lock();
			CString strFormat;
			strFormat.LoadString( IDS_BUILDER_CANT_OPEN );
			m_sMessage.Format( strFormat, (LPCTSTR)strFile );
			m_bAbort = TRUE;
			m_pSection.Unlock();
			break;
		}
	}
	
	if ( m_nPieceUsed > 0 )
	{
		m_oPieceSHA1.Finish();
		m_pPieceSHA1[ m_nPiecePos++ ] = m_oPieceSHA1;
	}
	
	return ( m_bAbort == FALSE );
}

/////////////////////////////////////////////////////////////////////////////
// CTorrentBuilder run : process a single file

BOOL CTorrentBuilder::ProcessFile(uint32_t nFile, LPCTSTR pszFile)
{
	m_pSection.Lock();
	m_sThisFile = pszFile;
	m_pSection.Unlock();
	
	HANDLE hFile = CreateFile( CString( _T("\\\\?\\") ) + pszFile, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL );
	if ( hFile == INVALID_HANDLE_VALUE )
		return FALSE;
	
	uint32_t nLow, nHigh;
	nLow = GetFileSize( hFile, &nHigh );
	QWORD nSize = ( (QWORD)nHigh << 32 ) + (QWORD)nLow;

	if ( m_bSHA1 ) m_pFileSHA1[ nFile ].Reset();
	if ( m_bED2K ) m_pFileED2K[ nFile ].BeginFile( nSize );
	if ( m_bTTH ) m_pFileTTH[ nFile ].BeginFile( 1, nSize );
	if ( m_bMD5 ) m_pFileMD5[ nFile ].Reset();
	
	while ( nSize > 0 && ! m_bAbort )
	{
		uint32_t nLimit	= min( m_nBuffer, m_nPieceSize - m_nPieceUsed );
		uint32_t nRead		= ( nSize > (QWORD)nLimit ) ? nLimit : (uint32_t)nSize;
		
		if ( ! ReadFile( hFile, m_pBuffer, nRead, &nRead, NULL ) || nRead == 0 )
			break;
		
		nSize -= (QWORD)nRead;
		m_nTotalPos += (QWORD)nRead;
		
		m_oPieceSHA1.Add( m_pBuffer, nRead );
		m_nPieceUsed += nRead;
		
		if ( m_bSHA1 )
			m_pFileSHA1[ nFile ].Add( m_pBuffer, nRead );

		if ( m_bED2K )
			m_pFileED2K[ nFile ].AddToFile( m_pBuffer, nRead );

		if ( m_bTTH )
			m_pFileTTH[ nFile ].AddToFile( m_pBuffer, nRead );


		if ( m_bMD5 )
			m_pFileMD5[ nFile ].Add( m_pBuffer, nRead );

		if ( m_nPieceUsed >= m_nPieceSize )
		{
			m_oPieceSHA1.Finish();
			m_pPieceSHA1[ m_nPiecePos++ ] = m_oPieceSHA1;
			m_oPieceSHA1.Reset();
			m_nPieceUsed = 0;
		}
	}

	if ( m_bSHA1 ) m_pFileSHA1[ nFile ].Finish();
	if ( m_bED2K ) m_pFileED2K[ nFile ].FinishFile();
	if ( m_bTTH ) m_pFileTTH[ nFile ].FinishFile();
	if ( m_bMD5 ) m_pFileMD5[ nFile ].Finish();

	CloseHandle( hFile );
	
	return ( nSize == 0 );
}

/////////////////////////////////////////////////////////////////////////////
// CTorrentBuilder run : write output

BOOL CTorrentBuilder::WriteOutput()
{
	CBENode pRoot;

	// Keys in sorted order

	if ( m_sTracker.GetLength() > 0 )
	{
		pRoot.Add( "announce" )->SetString( m_sTracker );
	}

	if ( m_sComment.GetLength() > 0 )
	{
		pRoot.Add( "comment" )->SetString( m_sComment );
	}

	pRoot.Add( "created by" )->SetString( _T("TorrentWizard ") + theApp.m_sVersion );

	pRoot.Add( "creation date" )->SetInt( (QWORD)time( NULL ) );

	pRoot.Add( "encoding" )->SetString( _T("UTF-8") );

	if ( CBENode* pInfo = pRoot.Add( "info" ) )
	{
		CString strFirst = m_pFiles.GetHead();
		if ( m_pFiles.size() == 1 )
		{
			int32_t nPos = strFirst.ReverseFind( '\\' );
			if ( nPos >= 0 ) strFirst = strFirst.Mid( nPos + 1 );
		
			if ( m_bED2K )
			{
				CMD4::Digest pFileED2K;
				m_pFileED2K[ 0 ].GetRoot( (uint8_t*)&pFileED2K[ 0 ] );
				pInfo->Add( "ed2k" )->SetString( &pFileED2K, sizeof CMD4::Digest );
			}

			pInfo->Add( "length" )->SetInt( m_nTotalSize );

			if ( m_bMD5 )
			{
				CMD5::Digest pFileMD5;
				m_pFileMD5[ 0 ].GetHash( (uint8_t*)&pFileMD5[ 0 ] );
				pInfo->Add( "md5sum" )->SetString( &pFileMD5, sizeof CMD5::Digest );
			}

			pInfo->Add( "name" )->SetString( strFirst );

			pInfo->Add( "piece length" )->SetInt( m_nPieceSize );

			{
				CAutoVectorPtr< CSHA::Digest > pPieceSHA1( new CSHA::Digest[ m_nPieceCount ] );
				for ( uint32_t i = 0 ; i < m_nPieceCount; ++i )
					m_pPieceSHA1[ i ].GetHash( (uint8_t*)&pPieceSHA1[ i ][ 0 ] );
				pInfo->Add( "pieces" )->SetString( pPieceSHA1, m_nPieceCount * sizeof CSHA::Digest );
			}

			if ( m_bPrivate )
				pInfo->Add( "private" )->SetInt( 1 );

			if ( m_bSHA1 )
			{
				CSHA::Digest pFileSHA1;
				m_pFileSHA1[ 0 ].GetHash( (uint8_t*)&pFileSHA1[ 0 ] );
				pInfo->Add( "sha1" )->SetString( &pFileSHA1, sizeof CSHA::Digest );
			}

			if ( ! m_sSource.IsEmpty() )
				pInfo->Add( "source" )->SetString( m_sSource );

			if ( m_bTTH )
			{
				CTigerTree::TigerTreeDigest pFileTTH;
				m_pFileTTH[ 0 ].GetRoot( (uint8_t*)&pFileTTH[ 0 ] );
				pInfo->Add( "tiger" )->SetString( &pFileTTH, sizeof CTigerTree::TigerTreeDigest );
		}
		}
		else
		{
			if ( CBENode* pFiles = pInfo->Add( "files" ) )
			{
				int32_t nCommonPath = 32000;
				int32_t nFile = 0;		
				POSITION pos = m_pFiles.GetHeadPosition();
				for ( ; pos ; nFile++ )
				{
					CString strThis = m_pFiles.GetNext( pos );
			
					if ( nFile == 0 )
						continue;
			
					LPCTSTR pszFirst	= strFirst;
					LPCTSTR pszThis		= strThis;
			
					for ( int32_t nPos = 0, nSlash = 0 ; nPos < nCommonPath ; nPos++ )
					{
						if ( pszThis[nPos] != pszFirst[nPos] ||
							 pszThis[nPos] == 0 || pszFirst[nPos] == 0 )
						{
							nCommonPath = nSlash;
							break;
						}
						else if ( pszThis[nPos] == '\\' )
						{
							nSlash = nPos;
						}
					}
				}
				nCommonPath ++;
				pos = m_pFiles.GetHeadPosition();
				for ( nFile = 0 ; pos ; nFile++ )
				{
					if ( CBENode* pFile = pFiles->Add() )
					{
						if ( m_bED2K )
						{
							CMD4::Digest pFileED2K;
							m_pFileED2K[ nFile ].GetRoot( (uint8_t*)&pFileED2K[ 0 ] );
							pFile->Add( "ed2k" )->SetString( &pFileED2K, sizeof CMD4::Digest );
						}

						pFile->Add( "length" )->SetInt( m_pFileSize[ nFile ] );

						if ( m_bMD5 )
						{
							CMD5::Digest pFileMD5;
							m_pFileMD5[ nFile ].GetHash( (uint8_t*)&pFileMD5[ 0 ] );
							pFile->Add( "md5sum" )->SetString( &pFileMD5, sizeof CMD5::Digest );
						}
				
						if ( CBENode* pPath = pFile->Add( "path" ) )
						{
							CString strFile = m_pFiles.GetNext( pos );
							strFile = strFile.Mid( nCommonPath );
							while ( strFile.GetLength() )
							{
								CString strPart = strFile.SpanExcluding( _T("\\/") );
								if ( strPart.IsEmpty() )
									break;
								pPath->Add()->SetString( strPart );					
								strFile = strFile.Mid( strPart.GetLength() );
								if ( strFile.GetLength() ) strFile = strFile.Mid( 1 );
							}
						}

						if ( m_bSHA1 )
						{
							CSHA::Digest pFileSHA1;
							m_pFileSHA1[ nFile ].GetHash( (uint8_t*)&pFileSHA1[ 0 ] );
							pFile->Add( "sha1" )->SetString( &pFileSHA1, sizeof CSHA::Digest );
						}

						if ( m_bTTH )
						{
							CTigerTree::TigerTreeDigest pFileTTH;
							m_pFileTTH[ nFile ].GetRoot( (uint8_t*)&pFileTTH[ 0 ] );
							pFile->Add( "tiger" )->SetString( &pFileTTH, sizeof CTigerTree::TigerTreeDigest );
					}
				}
			}
			}

			pInfo->Add( "name" )->SetString( m_sName );

			pInfo->Add( "piece length" )->SetInt( m_nPieceSize );

			{
				CAutoVectorPtr< CSHA::Digest > pPieceSHA1( new CSHA::Digest[ m_nPieceCount ] );
				for ( uint32_t i = 0 ; i < m_nPieceCount; ++i )
					m_pPieceSHA1[ i ].GetHash( (uint8_t*)&pPieceSHA1[ i ][ 0 ] );
				pInfo->Add( "pieces" )->SetString( pPieceSHA1, m_nPieceCount * sizeof CSHA::Digest );
			}

			if ( m_bPrivate )
				pInfo->Add( "private" )->SetInt( 1 );

			if ( ! m_sSource.IsEmpty() )
				pInfo->Add( "source" )->SetString( m_sSource );
		}
	}

	CBuffer pOutput;
	pRoot.Encode( &pOutput );
	
	HANDLE hFile = CreateFile( CString( _T("\\\\?\\") ) + m_sOutput, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
	if ( hFile == INVALID_HANDLE_VALUE )
	{
		m_pSection.Lock();
		CString strFormat;
		strFormat.LoadString( IDS_BUILDER_CANT_SAVE );
		m_sMessage.Format( strFormat, (LPCTSTR)m_sOutput );
		m_bAbort = TRUE;
		m_pSection.Unlock();
		return FALSE;
	}
	
	uint32_t nWrote = 0;
	WriteFile( hFile, pOutput.m_pBuffer, pOutput.m_nLength, &nWrote, NULL );
	CloseHandle( hFile );
	
	return TRUE;
}
