#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "BENode.h"
#include "BTInfo.h"
#include "Buffer.h"
#include "DownloadTask.h"
#include "DownloadGroups.h"
#include "Library.h"
#include "SharedFile.h"
#include "SharedFolder.h"
#include "Transfers.h"
#include <tinyxml2.h>
#include "ValueConv.h"
#include <fstream>

// Check if a string is a valid path/file name.
static bool IsValid(const std::wstring& str)
{
	return ! str.empty() && ( str.find(  L'?'  ) == std::wstring::npos ) && ( str != L"#ERROR#" );
}

//////////////////////////////////////////////////////////////////////
// CBTInfo construction

CBTInfo::CBTInfo()
	: m_nBlockSize		( 0ul )
	, m_nBlockCount		( 0ul )
	, m_pBlockBTH		( NULL )
	, m_nTotalUpload	( 0ull )
	, m_nTotalDownload	( 0ull )
	, m_nTrackerIndex	( -1 )
	, m_nTrackerMode	( tNull )
	, m_nEncoding		( Settings.BitTorrent.TorrentCodePage )
	, m_tCreationDate	( 0ul )
	, m_bPrivate		( FALSE )
	, m_nStartDownloads	( dtAlways )
	, m_bEncodingError	( false )
	, m_nTestByte		( 0ul )
	, m_nInfoSize		( 0ul )
	, m_nInfoStart		( 0ul )
{
	CBENode::m_nDefaultCP = Settings.BitTorrent.TorrentCodePage;
}

CBTInfo::CBTInfo(const CBTInfo& oSource)
	: m_nBlockSize		( 0ul )
	, m_nBlockCount		( 0ul )
	, m_pBlockBTH		( NULL )
	, m_nTotalUpload	( 0ull )
	, m_nTotalDownload	( 0ull )
	, m_nTrackerIndex	( -1 )
	, m_nTrackerMode	( tNull )
	, m_nEncoding		( Settings.BitTorrent.TorrentCodePage )
	, m_tCreationDate	( 0ul )
	, m_bPrivate		( FALSE )
	, m_nStartDownloads	( dtAlways )
	, m_bEncodingError	( false )
	, m_nTestByte		( 0ul )
	, m_nInfoSize		( 0ul )
	, m_nInfoStart		( 0ul )
{
	Assign( oSource );

	CBENode::m_nDefaultCP = Settings.BitTorrent.TorrentCodePage;
}

CBTInfo::~CBTInfo()
{
	Clear();
}

//////////////////////////////////////////////////////////////////////
// CBTFile construction

CBTInfo::CBTFile::CBTFile(const CBTInfo* pInfo, const CBTFile* pBTFile)
	: m_pInfo			( pInfo )
	, m_nOffset			( pBTFile ? pBTFile->m_nOffset : 0 )
{
	if ( pBTFile )
	{
		CShareazaFile::Assign( *pBTFile );
	}
}

const std::wstring& CBTInfo::CBTFile::FindFile()
{
	std::wstring strShortPath;
	int32_t nSlash = m_sPath.find(  L'\\'  );
	if ( nSlash != -1 )
		strShortPath = m_sPath.substr( std::min( size_t(  nSlash + 1  ), m_sPath.size() ) );

	StringIList mFolders;

	// Try complete folder
	mFolders.push_back( Settings.Downloads.CompletePath );

	// Try all possible download folders
	DownloadGroups.GetFolders( mFolders );

	// Try folder of original .torrent
	mFolders.push_back( m_pInfo->m_sPath.substr( 0,  m_pInfo->m_sPath.rfind(  L'\\'  )  ) );

	for ( auto it = mFolders.begin() ; it != mFolders.end() ; ++it )
	{
		const std::wstring& sFolder = *it;

		std::wstring strFile = sFolder + L"\\" + m_sPath;
		if ( GetFileSize( strFile.c_str() ) == m_nSize )
		{
			m_sBestPath = strFile;
			return m_sBestPath;
		}

		// ... without outer file directory
		if ( ! strShortPath.empty() )
		{
			strFile = sFolder + L"\\" + strShortPath;
			if ( GetFileSize( strFile.c_str() ) == m_nSize )
			{
				m_sBestPath = strFile;
				return m_sBestPath;
			}
		}
	}

	CQuickLock oLock( Library.m_pSection );

	// Try find file by hash/size
	if ( const CLibraryFile* pShared = LibraryMaps.LookupFileByHash( this, FALSE, TRUE ) )
	{
		const std::wstring strFile = pShared->GetPath();
		if ( GetFileSize( strFile.c_str() ) == m_nSize )
		{
			m_sBestPath = strFile;
			return m_sBestPath;
		}
	}

	// Try find by name only
	if ( const CLibraryFile* pShared = LibraryMaps.LookupFileByName( m_sName.c_str(), m_nSize, FALSE, TRUE ) )
	{
		const std::wstring strFile = pShared->GetPath();
		if ( GetFileSize( strFile.c_str() ) == m_nSize )
		{
			m_sBestPath = strFile;
			return m_sBestPath;
		}
	}

	m_sBestPath.clear();
	return m_sPath;
}

//////////////////////////////////////////////////////////////////////
// CBTInfo clear

void CBTInfo::Clear()
{
	m_oMD5.clear();
	m_oBTH.clear();
	m_oSHA1.clear();
	m_oED2K.clear();
	m_oTiger.clear();
	m_sName.clear();
	m_sPath.clear();
	m_sURL.clear();
	m_nSize				= SIZE_UNKNOWN;

	m_oNodes.clear();
	m_sURLs.clear();

	m_nBlockSize		= 0;
	m_nBlockCount		= 0;
	delete [] m_pBlockBTH;
	m_pBlockBTH			= NULL;

	m_nTotalUpload		= 0;
	m_nTotalDownload	= 0;

	for ( auto it = m_pFiles.begin() ; it != m_pFiles.end() ; ++it )
		delete *it;
	m_pFiles.clear();

	m_nEncoding			= Settings.BitTorrent.TorrentCodePage;
	m_sComment.clear();
	m_tCreationDate		= 0;
	m_sCreatedBy.clear();
	m_bPrivate			= FALSE;
	m_nStartDownloads	= dtAlways;
	m_oTrackers.clear();
	m_nTrackerIndex		= -1;
	m_nTrackerMode		= tNull;
	m_bEncodingError	= false;
	m_pTestSHA1.Reset();
	m_nTestByte			= 0;
	m_pSource.Clear();
	m_nInfoSize			= 0;
	m_nInfoStart		= 0;
}

//////////////////////////////////////////////////////////////////////
// CBTInfo copy

CBTInfo& CBTInfo::Assign(const CBTInfo& oSource)
{
	Clear();

	CShareazaFile::Assign( oSource );

	for ( auto it = oSource.m_sURLs.begin() ; it != oSource.m_sURLs.end() ; ++it )
		m_sURLs.push_back( *it );

	m_nBlockSize		= oSource.m_nBlockSize;
	m_nBlockCount		= oSource.m_pBlockBTH ? oSource.m_nBlockCount : 0;
	if ( oSource.m_pBlockBTH )
	{
		m_pBlockBTH = new Hashes::BtPureHash[ m_nBlockCount ];
		std::copy( oSource.m_pBlockBTH, oSource.m_pBlockBTH + m_nBlockCount,
			m_pBlockBTH );
	}

	m_nTotalUpload		= oSource.m_nTotalUpload;
	m_nTotalDownload	= oSource.m_nTotalDownload;

	for ( auto it = oSource.m_pFiles.begin() ; it != oSource.m_pFiles.end() ; ++it )
		m_pFiles.push_back( new CBTFile( this, *it ) );

	m_nEncoding			= oSource.m_nEncoding;
	m_sComment			= oSource.m_sComment;
	m_tCreationDate		= oSource.m_tCreationDate;
	m_sCreatedBy		= oSource.m_sCreatedBy;
	m_bPrivate			= oSource.m_bPrivate;
	m_nStartDownloads	= oSource.m_nStartDownloads;

	for ( INT_PTR i = 0; i < oSource.m_oTrackers.size(); ++i )
		m_oTrackers.push_back( oSource.m_oTrackers[ i ] );

	for ( auto it = oSource.m_oNodes.begin() ; it != oSource.m_oNodes.end() ; ++it )
		m_oNodes.push_back( *it );

	m_nTrackerIndex		= oSource.m_nTrackerIndex;
	m_nTrackerMode		= oSource.m_nTrackerMode;
	m_bEncodingError	= oSource.m_bEncodingError;
	m_pTestSHA1			= oSource.m_pTestSHA1;
	m_nTestByte			= oSource.m_nTestByte;

	m_pSource.Add( oSource.m_pSource.m_pBuffer, oSource.m_pSource.m_nLength );
	m_nInfoSize			= oSource.m_nInfoSize;
	m_nInfoStart		= oSource.m_nInfoStart;
	return *this;
}

//////////////////////////////////////////////////////////////////////
// CBTInfo serialize

// History:
// 7 - redesigned tracker list (ryo-oh-ki)
// 8 - removed m_nFilePriority (ryo-oh-ki)
// 9 - added m_sName (ryo-oh-ki)
// 10 - added m_pSource (ivan386)
// 11 - added m_nInfoStart and m_nInfoSize (ivan386)


//////////////////////////////////////////////////////////////////////
// CBTInfo::CBTFile serialize


//////////////////////////////////////////////////////////////////////
// CBTInfo load .torrent file

BOOL CBTInfo::LoadTorrentFile(const wchar_t* pszFile)
{
	HANDLE hFile = CreateFileW( pszFile, GENERIC_READ,
		FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL, NULL );
	if ( hFile != INVALID_HANDLE_VALUE )
	{
		LARGE_INTEGER liSize = {};
		GetFileSizeEx( hFile, &liSize );
		uint32_t nLength = (uint32_t)liSize.QuadPart;
		m_sPath = pszFile;

		if ( nLength < 20 * 1024 * 1024 && nLength != 0 )
		{
			m_pSource.Clear();
			if ( m_pSource.EnsureBuffer( nLength ) )
			{
				DWORD dwRead = 0;
				if ( ! ReadFile( hFile, m_pSource.m_pBuffer, nLength, &dwRead, NULL ) )
					CRazaFileException::ThrowOsError( GetLastError() );
				m_pSource.m_nLength = dwRead;

				CloseHandle( hFile );
				return LoadTorrentBuffer( &m_pSource );
			}
		}
		CloseHandle( hFile );
	}

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CBTInfo save .torrent file

BOOL CBTInfo::SaveTorrentFile(const std::wstring& sFolder)
{
	if ( ! IsAvailable() )
		return FALSE;

	if ( m_pSource.m_nLength == 0 )
		return FALSE;

	std::wstring strPath = sFolder + L"\\" + SafeFilename( m_sName + L".torrent" );
	if ( _wcsicmp( m_sPath.c_str(), strPath.c_str() ) == 0 )
		// Same file
		return TRUE;

	HANDLE hFile = CreateFileW( strPath.c_str(), GENERIC_WRITE, 0, NULL,
		CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
	if ( hFile == INVALID_HANDLE_VALUE )
		return FALSE;

	DWORD dwWritten = 0;
	if ( ! WriteFile( hFile, m_pSource.m_pBuffer, m_pSource.m_nLength, &dwWritten, NULL ) ||
		dwWritten != m_pSource.m_nLength )
	{
		CloseHandle( hFile );
		return FALSE;
	}
	CloseHandle( hFile );

	m_sPath = strPath;

	return TRUE;
}

#define MAX_PIECE_SIZE (16 * 1024)
BOOL CBTInfo::LoadInfoPiece(uint8_t *pPiece, uint32_t nPieceSize, uint32_t nInfoSize, uint32_t nInfoPiece)
{
	assert( nPieceSize <= MAX_PIECE_SIZE );
	if ( nPieceSize > MAX_PIECE_SIZE )
		return FALSE;

	if ( m_pSource.m_nLength == 0 && nInfoPiece == 0 )
	{
		CBENode oRoot;
		if ( GetTrackerCount() > 0 )
		{
			oRoot.Add("announce")->SetString(GetTrackerAddress());

			if ( GetTrackerCount() > 1 )
			{
				CBENode* pList = oRoot.Add("announce-list")->Add();
				for ( int32_t i = 0; i < GetTrackerCount(); i++ )
				{
					pList->Add()->SetString(GetTrackerAddress( i ));
				}
			}

		}
		oRoot.Add("info")->SetInt(0);
		oRoot.Encode(&m_pSource);
		m_pSource.m_nLength -= 4;
		m_nInfoStart = m_pSource.m_nLength;
	}

	QWORD nPieceStart = nInfoPiece * MAX_PIECE_SIZE;

	if ( nPieceStart == ( m_pSource.m_nLength - m_nInfoStart ) )
	{
		m_pSource.Add( pPiece, nPieceSize );

		if ( m_pSource.m_nLength - m_nInfoStart == nInfoSize )
		{
			m_pSource.Add( "e", 1 );
			return LoadTorrentBuffer( &m_pSource );
		}
	}
	return FALSE;
}

int32_t CBTInfo::NextInfoPiece() const
{
	if ( m_pSource.m_nLength == 0 )
		return 0;
	else if ( m_pSource.m_nLength > m_nInfoStart && ! m_nInfoSize )
		return ( m_pSource.m_nLength - m_nInfoStart ) / MAX_PIECE_SIZE;

	return -1;
}

uint32_t CBTInfo::GetInfoPiece(uint32_t nPiece, uint8_t **pInfoPiece) const
{
	uint32_t nPiceStart = MAX_PIECE_SIZE * nPiece;
	if ( m_nInfoSize && m_nInfoStart &&
		m_pSource.m_nLength > m_nInfoStart + m_nInfoSize &&
		nPiceStart < m_nInfoSize )
	{
		*pInfoPiece = &m_pSource.m_pBuffer[ m_nInfoStart + nPiceStart ];
		uint32_t nPiceSize = m_nInfoSize - nPiceStart;
		return nPiceSize > MAX_PIECE_SIZE ? MAX_PIECE_SIZE : nPiceSize;
	}
	return 0;
}

uint32_t CBTInfo::GetInfoSize() const
{
	return m_nInfoSize;
}


//////////////////////////////////////////////////////////////////////
// CBTInfo load torrent info from buffer

BOOL CBTInfo::LoadTorrentBuffer(const CBuffer* pBuffer)
{
	CBENode* pNode = CBENode::Decode( pBuffer );
	if ( ! pNode )
	{
		wprintf( L"[BT] Failed to decode torrent data: %s\n", pBuffer->ReadString( (size_t)-1 ).c_str() );
		return FALSE;
	}

	const BOOL bResult = LoadTorrentTree( pNode );
	delete pNode;
	return bResult;
}

//////////////////////////////////////////////////////////////////////
// CBTInfo load torrent info from tree

BOOL CBTInfo::LoadTorrentTree(const CBENode* pRoot)
{
	assert( ! m_pBlockBTH );

	wprintf( L"[BT] Loading torrent tree: %s\n", pRoot->Encode().c_str() );

	if ( ! pRoot->IsType( CBENode::beDict ) )
		return FALSE;

	// Get the info node
	const CBENode* pInfo = pRoot->GetNode( "info" );
	if ( ! pInfo || ! pInfo->IsType( CBENode::beDict ) )
		return FALSE;

	if ( m_oBTH )
	{
		CSHA oSHA = pInfo->GetSHA1();
		Hashes::BtHash oBTH;
		oSHA.GetHash( &oBTH[ 0 ] );
		oBTH.validate();

		if ( oBTH != m_oBTH )
			return FALSE;
	}

	// Get the encoding (from torrents that have it)
	m_nEncoding = 0;
	const CBENode* pEncoding = pRoot->GetNode( "codepage" );
	if ( pEncoding && pEncoding->IsType( CBENode::beInt ) )
	{
		// "codepage" style (UNIT giving the exact Windows code page)
		m_nEncoding = (UINT)pEncoding->GetInt();
	}
	else
	{
		// "encoding" style (String representing the encoding to use)
		pEncoding = pRoot->GetNode( "encoding" );
		if ( pEncoding && pEncoding->IsType( CBENode::beString ) )
		{
			std::wstring strEncoding = pEncoding->GetString();

			if ( strEncoding.length() < 3 )
				wprintf( L"Torrent 'encoding' node too short\n" );
			else if ( StrIStr( strEncoding.c_str() , L"UTF-8" ) != NULL ||
					  StrIStr( strEncoding.c_str() , L"UTF8" ) != NULL )
				m_nEncoding = CP_UTF8;
			else if ( StrIStr( strEncoding.c_str() , L"ANSI" ) != NULL )
				m_nEncoding = CP_ACP;
			else if ( StrIStr( strEncoding.c_str() , L"BIG5" ) != NULL )
				m_nEncoding = 950;
			else if ( StrIStr( strEncoding.c_str() , L"Korean" ) != NULL )
				m_nEncoding = 949;
			else if ( StrIStr( strEncoding.c_str() , L"UHC" ) != NULL )
				m_nEncoding = 949;
			else if ( StrIStr( strEncoding.c_str() , L"Chinese" ) != NULL )
				m_nEncoding = 936;
			else if ( StrIStr( strEncoding.c_str() , L"GB2312" ) != NULL )
				m_nEncoding = 936;
			else if ( StrIStr( strEncoding.c_str() , L"GBK" ) != NULL )
				m_nEncoding = 936;
			else if ( StrIStr( strEncoding.c_str() , L"Japanese" ) != NULL )
				m_nEncoding = 932;
			else if ( StrIStr( strEncoding.c_str() , L"Shift-JIS" ) != NULL )
				m_nEncoding = 932;
			else if ( _wcsnicmp( strEncoding.c_str() , L"Windows-", 8 ) == 0 )
			{
				UINT nEncoding = 0;
				strEncoding = strEncoding.substr( std::min( size_t(  8  ), strEncoding.size() ) );
				if ( ( swscanf_s( strEncoding.c_str(), L"%u", &nEncoding ) == 1 ) && ( nEncoding > 0 ) )
				{
					m_nEncoding = nEncoding;
				}
			}
			else if ( _wcsnicmp( strEncoding.c_str() , L"CP", 2 ) == 0 )
			{
				UINT nEncoding = 0;
				strEncoding = strEncoding.substr( std::min( size_t(  2  ), strEncoding.size() ) );
				if ( ( swscanf_s( strEncoding.c_str(), L"%u", &nEncoding ) == 1 ) && ( nEncoding > 0 ) )
				{
					m_nEncoding = nEncoding;
				}
			}
		}
	}

	// Get the comments (if present)
	m_sComment = pRoot->GetStringFromSubNode( "comment", m_nEncoding );

	// Get the creation date (if present)
	const CBENode* pDate = pRoot->GetNode( "creation date" );
	if ( ( pDate ) &&  ( pDate->IsType( CBENode::beInt )  ) )
	{
		m_tCreationDate = (uint32_t)pDate->GetInt();
		// CTime pTime( (time_t)m_tCreationDate );
		// theApp.Message( MSG_NOTICE, pTime.Format( L"%Y-%m-%d %H:%M:%S") ) );
	}

	// Get the creator (if present)
	m_sCreatedBy = pRoot->GetStringFromSubNode( "created by", m_nEncoding );

	// Get nodes for DHT (if present) BEP 0005
	const CBENode* pNodeList = pRoot->GetNode( "nodes" );
	if ( pNodeList && pNodeList->IsType( CBENode::beList ) )
	{
		for ( int32_t i = 0 ; i < pNodeList->GetCount() ; ++i )
		{
			const CBENode* pNode = pNodeList->GetNode( i );
			if ( pNode && pNode->IsType( CBENode::beList ) && pNode->GetCount() == 2 )
			{
				const CBENode* pHost = pNode->GetNode( 0 );
				const CBENode* pPort = pNode->GetNode( 1 );
				if ( pHost && pHost->IsType( CBENode::beString ) && pPort && pPort->IsType( CBENode::beInt ) )
				{
					std::wstring sHost;
					sHost = std::format( L"{}:{}",  pHost->GetString().c_str(),  (uint16_t)pPort->GetInt()  );
					m_oNodes.push_back( sHost );
				}
			}
		}
	}


	// Get announce-list (if present)
	CBENode* pAnnounceList = pRoot->GetNode( "announce-list" );
	if ( ( pAnnounceList ) && ( pAnnounceList->IsType( CBENode::beList ) ) )
	{
		m_nTrackerMode = tMultiFinding;

		// Loop through all the tiers
		for ( int32_t nTier = 0 ; nTier < pAnnounceList->GetCount() ; nTier++ )
		{
			const CBENode* pSubList = pAnnounceList->GetNode( nTier );
			if ( ( pSubList ) && ( pSubList->IsType( CBENode::beList ) ) )
			{
				std::list< std::wstring > pTrackers;
				// Read in the trackers
				for ( int32_t nTracker = 0 ; nTracker < pSubList->GetCount() ; nTracker++ )
				{
					const CBENode* pTracker = pSubList->GetNode( nTracker );
					if ( ( pTracker ) &&  ( pTracker->IsType( CBENode::beString )  ) )
					{
						// Get the tracker
						std::wstring strTracker = pTracker->GetString();

						// Check tracker is valid
						if ( StartsWith( strTracker, L"http://" ) ||
							 StartsWith( strTracker, L"udp://" ) )
						{
							// Store HTTP tracker
							pTrackers.push_back( strTracker );
						}
						//else unknown tracker
					}
				}

				if ( ! pTrackers.empty() )
				{
					// Randomize the tracker order in this tier
					if ( pTrackers.size() > 1 )
					{
						for ( auto it = pTrackers.begin() ; it != pTrackers.end() ; )
						{
							if ( GetRandomNum( 0, 1 ) )
							{
								std::wstring strTemp = *it;
								it = pTrackers.erase( it );

								if ( GetRandomNum( 0, 1 ) )
									pTrackers.push_front( strTemp );
								else
									pTrackers.push_back( strTemp );
							}
							else
							{
								++it;
							}
						}
					}

					// Store the trackers
					for ( auto it = pTrackers.begin() ; it != pTrackers.end() ; ++it )
					{
						// Create the tracker and add it to the list
						AddTracker( CBTTracker( it->c_str(), nTier ) );
					}
					// Delete temporary storage
					pTrackers.clear();
				}
			}
		}

		SetTrackerNext();
	}

	// Get announce
	const CBENode* pAnnounce = pRoot->GetNode( "announce" );
	if ( pAnnounce && pAnnounce->IsType( CBENode::beString ) )
	{
		// Get the tracker
		std::wstring strTracker = pAnnounce->GetString();

		// Store it if it's valid. (Some torrents have invalid trackers)
		if ( StartsWith( strTracker, L"http://" ) ||
			 StartsWith( strTracker, L"udp://" ) )
		{
			// Announce node is ignored by multi-tracker torrents
			if ( m_oTrackers.empty() )
			{
				// Set the torrent to be a single-tracker torrent
				m_nTrackerMode = tSingle;
				SetTracker( strTracker );
			}
		}
		//else unknown tracker
	}

	// Get the private flag (if present)
	const CBENode* pPrivate = pInfo->GetNode( "private" );
	if ( ( pPrivate ) &&  ( pPrivate->IsType( CBENode::beInt )  ) )
		m_bPrivate = ( pPrivate->GetInt() != 0 );

	// Get the name
	m_sName = pInfo->GetStringFromSubNode( "name", m_nEncoding );

	// If we still don't have a name, generate one
	if ( m_sName.empty() )
		m_sName = std::format( L"Unnamed_Torrent_{}",  GetRandomNum( 0, _I32_MAX )  );

	// Get the piece stuff
	const CBENode* pPL = pInfo->GetNode( "piece length" );
	if ( ! pPL || ! pPL->IsType( CBENode::beInt ) ) return FALSE;
	m_nBlockSize = (uint32_t)pPL->GetInt();
	if ( ! m_nBlockSize ) return FALSE;

	const CBENode* pHash = pInfo->GetNode( "pieces" );
	if ( ! pHash || ! pHash->IsType( CBENode::beString ) ) return FALSE;
	if ( pHash->m_nValue % Hashes::Sha1Hash::byteCount ) return FALSE;
	m_nBlockCount = (uint32_t)( pHash->m_nValue / Hashes::Sha1Hash::byteCount );
	if ( ! m_nBlockCount || m_nBlockCount > 209716 ) return FALSE;

	m_pBlockBTH = new Hashes::BtPureHash[ m_nBlockCount ];

	std::copy( static_cast< const Hashes::BtHash::RawStorage* >( pHash->m_pValue ),
		static_cast< const Hashes::BtHash::RawStorage* >( pHash->m_pValue ) + m_nBlockCount,
		m_pBlockBTH );

	// Hash info
	if ( const CBENode* pSHA1 = pInfo->GetNode( "sha1" ) )
	{
		if ( ! pSHA1->IsType( CBENode::beString ) || pSHA1->m_nValue != Hashes::Sha1Hash::byteCount ) return FALSE;
		m_oSHA1 = *static_cast< const Hashes::BtHash::RawStorage* >( pSHA1->m_pValue );
	}

	// TODO: BitComet LT-Seeding - http://wiki.bitcomet.com/long-term_seeding
	// Long-Term-seeding protocol is proprietary property belonging to the BitComet Development team.
	// Looks like changed SHA1.
	//{
	//}

	if ( const CBENode* pED2K = pInfo->GetNode( "ed2k" ) )
	{
		if ( ! pED2K->IsType( CBENode::beString ) || pED2K->m_nValue != Hashes::Ed2kHash::byteCount ) return FALSE;
		m_oED2K = *static_cast< const Hashes::Ed2kHash::RawStorage* >( pED2K->m_pValue );
	}

	if ( const CBENode* pMD5 = pInfo->GetNode( "md5sum" ) )
	{
		if ( ! pMD5->IsType( CBENode::beString ) )
		{
			return FALSE;
		}
		else if ( pMD5->m_nValue == Hashes::Md5Hash::byteCount )
		{
			m_oMD5 = *static_cast< const Hashes::Md5Hash::RawStorage* >( pMD5->m_pValue );
		}
		else if ( pMD5->m_nValue == Hashes::Md5Hash::byteCount * 2 )
		{
			std::string tmp;
			tmp.append( (const char*)pMD5->m_pValue, (size_t)pMD5->m_nValue );
			m_oMD5.fromString( AnsiDecode(tmp.c_str()).c_str() );
		}
		else
		{
			return FALSE;
		}
	}

	if ( const CBENode* pTiger = pInfo->GetNode( "tiger" ) )
	{
		if ( ! pTiger->IsType( CBENode::beString ) || pTiger->m_nValue != Hashes::TigerHash::byteCount ) return FALSE;
		m_oTiger = *static_cast< const Hashes::TigerHash::RawStorage* >( pTiger->m_pValue );
	}

	// Details on file (or files).
	if ( const CBENode* pSingleLength = pInfo->GetNode( "length" ) )
	{
		if ( ! pSingleLength->IsType( CBENode::beInt ) )
			return FALSE;
		m_nSize = (QWORD)pSingleLength->GetInt();
		if ( ! m_nSize )
			return FALSE;

		CBTFile* pBTFile = new CBTFile( this );
		if ( ! pBTFile )
			// Out of memory
			return FALSE;

		pBTFile->m_sPath = m_sName;
		pBTFile->m_sName = PathFindFileName( m_sName.c_str() );
		pBTFile->m_nSize = m_nSize;
		pBTFile->m_oSHA1 = m_oSHA1;
		pBTFile->m_oTiger = m_oTiger;
		pBTFile->m_oED2K = m_oED2K;
		pBTFile->m_oMD5 = m_oMD5;
		m_pFiles.push_back( pBTFile );
	pBTFile = NULL;	// Ownership transferred to m_pFiles

		// Add sources from torrents - DWK
		if ( const CBENode* pSources = pRoot->GetNode( "sources" ) )
		{
			if( pSources->IsType( CBENode::beList ) )
			{
				const int32_t nSources = pSources->GetCount();
				for ( int32_t nSource = 0 ; nSource < nSources; ++nSource )
				{
					if ( const CBENode* pSource = pSources->GetNode( nSource ) )
						if( pSource->IsType(CBENode::beString) )
							m_sURLs.push_back( pSource->GetString() );
				}
			}
		}

		// BEP 19 : WebSeed - HTTP/FTP Seeding (GetRight style) : http://bittorrent.org/beps/bep_0019.html
		// TODO: Support multi-file torrents
		if ( const CBENode* pUrlList = pRoot->GetNode( "url-list" ) )
		{
			if ( pUrlList->IsType( CBENode::beList ) )
			{
				const int32_t nUrls = pUrlList->GetCount();
				for ( int32_t nUrl = 0; nUrl < nUrls; ++nUrl )
				{
					if ( const CBENode* pUrl = pUrlList->GetNode( nUrl ) )
						if ( pUrl->IsType( CBENode::beString ) )
							m_sURLs.push_back( pUrl->GetString() );
				}
			}
		}
	}
	else if ( const CBENode* pFiles = pInfo->GetNode( "files" ) )
	{
		std::wstring strPath;

		if ( ! pFiles->IsType( CBENode::beList ) ) return FALSE;
		int32_t nFiles = pFiles->GetCount();
		if ( ! nFiles || nFiles > 8192 * 8 ) return FALSE;

		m_nSize = 0;

		QWORD nOffset = 0;
		for ( int32_t nFile = 0 ; nFile < nFiles ; nFile++ )
		{
			CBTFile* pBTFile = new CBTFile( this );
			if ( ! pBTFile )
				// Out of Memory
				return FALSE;

			const CBENode* pFile = pFiles->GetNode( nFile );
			if ( ! pFile || ! pFile->IsType( CBENode::beDict ) ) { delete pBTFile; return FALSE; }

			const CBENode* pLength = pFile->GetNode( "length" );
			if ( ! pLength || ! pLength->IsType( CBENode::beInt ) ) { delete pBTFile; return FALSE; }
			pBTFile->m_nSize = (QWORD)pLength->GetInt();

			pBTFile->m_nOffset = nOffset;

			strPath.clear();

			// Try path.utf8 if it's set
			const CBENode* pPath = pFile->GetNode( "path.utf-8" );
			if ( pPath && pPath->IsType( CBENode::beList ) )
			{
				const CBENode* pPart = pPath->GetNode( 0 );
				if ( pPart && pPart->IsType( CBENode::beString ) )
					strPath = pPart->GetString();
			}

			// Get the regular path
			pPath = pFile->GetNode( "path" );
			if ( ! pPath || ! pPath->IsType( CBENode::beList ) ) { delete pBTFile; return FALSE; }

			const CBENode* pPathPart = pPath->GetNode( 0 );
			if ( pPathPart && pPathPart->IsType( CBENode::beString ) )
			{
				if ( ! IsValid( strPath ) )
				{
					// Get the path
					strPath = pPathPart->GetString();
				}
				else
				{
					// Check the path matches the .utf path
					std::wstring strCheck =  pPathPart->GetString();
					if ( strPath != strCheck )
						m_bEncodingError = true;
					// Switch back to the UTF-8 path
					pPath = pFile->GetNode( "path.utf-8" );
				}
			}

			// If that didn't work, try decoding the path
			if ( ! IsValid( strPath ) )
			{
				// There was an error reading the path
				m_bEncodingError = true;
				// Open path node
				pPath = pFile->GetNode( "path" );
				if ( pPath )
				{
					const CBENode* pPart = pPath->GetNode( 0 );
					if ( pPart->IsType( CBENode::beString ) )
						strPath = pPart->DecodeString(m_nEncoding);
				}
			}

			if ( ! pPath || ! pPath->IsType( CBENode::beList ) ) { delete pBTFile; return FALSE; }
			if ( _wcsicmp( strPath.c_str(), L"#ERROR#" ) == 0 ) { delete pBTFile; return FALSE; }

			pBTFile->m_sName = PathFindFileName( strPath.c_str() );

			// Hack to prefix all
			pBTFile->m_sPath = SafeFilename( m_sName );

			for ( int32_t nPath = 0 ; nPath < pPath->GetCount() ; nPath++ )
			{
				const CBENode* pPart = pPath->GetNode( nPath );
				if ( ! pPart || ! pPart->IsType( CBENode::beString ) ) { delete pBTFile; return FALSE; }

				const int32_t nPathLength = pBTFile->m_sPath.length();
				if ( nPathLength && pBTFile->m_sPath[  nPathLength - 1  ] != L'\\' )
					pBTFile->m_sPath += L'\\';

				// Get the path

				// Check for encoding error
				if ( _wcsicmp( pPart->GetString().c_str(), L"#ERROR#" ) == 0 )
					strPath = SafeFilename( pPart->DecodeString( m_nEncoding ), true );
				else
					strPath = SafeFilename( pPart->GetString(), true );

				pBTFile->m_sPath += strPath;
			}

			if ( const CBENode* pSHA1 = pFile->GetNode( "sha1" ) )
			{
				if ( ! pSHA1->IsType( CBENode::beString ) )
				{
					{ delete pBTFile; return FALSE; }
				}
				else if ( pSHA1->m_nValue == Hashes::Sha1Hash::byteCount )
				{
					pBTFile->m_oSHA1 =
						*static_cast< const Hashes::Sha1Hash::RawStorage* >( pSHA1->m_pValue );
				}
				else if ( pSHA1->m_nValue == Hashes::Sha1Hash::byteCount * 2 )
				{
					std::string tmp;
					tmp.append( (const char*)pSHA1->m_pValue, (size_t)pSHA1->m_nValue );
					pBTFile->m_oSHA1.fromString( AnsiDecode(tmp.c_str()).c_str() );
				}
				else
				{
					{ delete pBTFile; return FALSE; }
				}
			}

			if ( const CBENode* pED2K = pFile->GetNode( "ed2k" ) )
			{
				if ( ! pED2K->IsType( CBENode::beString ) ||
					   pED2K->m_nValue != Hashes::Ed2kHash::byteCount ) { delete pBTFile; return FALSE; }
				pBTFile->m_oED2K =
					*static_cast< Hashes::Ed2kHash::RawStorage* >( pED2K->m_pValue );
			}

			if ( const CBENode* pMD5 = pFile->GetNode( "md5sum" ) )
			{
				if ( ! pMD5->IsType( CBENode::beString ) )
				{
					{ delete pBTFile; return FALSE; }
				}
				else if ( pMD5->m_nValue == Hashes::Md5Hash::byteCount )
				{
					pBTFile->m_oMD5 =
						*static_cast< const Hashes::Md5Hash::RawStorage* >( pMD5->m_pValue );
				}
				else if ( pMD5->m_nValue == Hashes::Md5Hash::byteCount * 2 )
				{
					std::string tmp;
					tmp.append( (const char*)pMD5->m_pValue, (size_t)pMD5->m_nValue );
					pBTFile->m_oMD5.fromString( AnsiDecode(tmp.c_str()).c_str() );
				}
				else
				{
					{ delete pBTFile; return FALSE; }
				}
			}

			if ( const CBENode* pTiger = pFile->GetNode( "tiger" ) )
			{
				if ( ! pTiger->IsType( CBENode::beString ) ||
					   pTiger->m_nValue != Hashes::TigerHash::byteCount ) { delete pBTFile; return FALSE; }
				pBTFile->m_oTiger =
					*static_cast< Hashes::TigerHash::RawStorage* >( pTiger->m_pValue );
			}

			m_nSize += pBTFile->m_nSize;
			nOffset += pBTFile->m_nSize;

			m_pFiles.push_back( pBTFile );
		}

		if ( nFiles == 1 )
		{
			// Single file in a multi-file torrent

			// Reset the name
			m_sName = strPath;

			// Set data/file hashes (if they aren't)
			CBTFile* pSingleFile = m_pFiles.front();
			if ( pSingleFile->m_oSHA1 )
			{
				m_oSHA1 = pSingleFile->m_oSHA1;
			}
			else if ( m_oSHA1 )
			{
				pSingleFile->m_oSHA1 = m_oSHA1;
			}

			if ( pSingleFile->m_oED2K )
			{
				m_oED2K = pSingleFile->m_oED2K;
			}
			else if ( m_oED2K )
			{
				pSingleFile->m_oED2K = m_oED2K;
			}

			if ( pSingleFile->m_oMD5 )
			{
				m_oMD5 = pSingleFile->m_oMD5;
			}
			else if ( m_oMD5 )
			{
				pSingleFile->m_oMD5 = m_oMD5;
			}

			if ( pSingleFile->m_oTiger )
			{
				m_oTiger = pSingleFile->m_oTiger;
			}
			else if ( m_oTiger )
			{
				pSingleFile->m_oTiger = m_oTiger;
			}
		}
	}
	else
	{
		return FALSE;
	}

	if ( ( m_nSize + m_nBlockSize - 1 ) / m_nBlockSize != m_nBlockCount )
		return FALSE;

	if ( ! CheckFiles() ) return FALSE;

	CSHA oSHA = pInfo->GetSHA1();
	oSHA.GetHash( &m_oBTH[ 0 ] );
	m_oBTH.validate();

	if ( m_pSource.m_nLength > 0
		 && pInfo->m_nSize
		 && pInfo->m_nPosition + pInfo->m_nSize < m_pSource.m_nLength )
	{
		Hashes::BtHash oBTH;
		CSHA pBTH;
		pBTH.Add( &m_pSource.m_pBuffer[pInfo->m_nPosition], (uint32_t)pInfo->m_nSize );
		pBTH.Finish();
		pBTH.GetHash( &oBTH[0] );

		if ( oBTH == m_oBTH )
		{
			m_nInfoStart = (uint32_t)pInfo->m_nPosition;
			m_nInfoSize	 = (uint32_t)pInfo->m_nSize;
		}
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CBTInfo load torrent info from tree

BOOL CBTInfo::CheckFiles()
{
	for ( auto it = m_pFiles.begin() ; it != m_pFiles.end() ; ++it )
	{
		CBTFile* pBTFile = *it;
		pBTFile->m_sPath.erase( 0, pBTFile->m_sPath.find_first_not_of( L" \t\r\n" ) ), pBTFile->m_sPath.erase( pBTFile->m_sPath.find_last_not_of( L" \t\r\n" ) + 1 );

		const wchar_t* pszPath = pBTFile->m_sPath.c_str();

		if ( pszPath == NULL || *pszPath == 0 ) return FALSE;
		if ( pszPath[1] == ':' ) return FALSE;
		if ( *pszPath == '\\' || *pszPath == '/' ) return FALSE;
		if ( wcsstr( pszPath, L"..\\" ) != NULL ) return FALSE;
		if ( wcsstr( pszPath, L"../" ) != NULL ) return FALSE;
	}

	return m_pFiles.size() > 0;
}

//////////////////////////////////////////////////////////////////////
// CBTInfo block testing

void CBTInfo::BeginBlockTest()
{
	assert( IsAvailable() );
	assert( m_pBlockBTH != NULL );

	m_pTestSHA1.Reset();
	m_nTestByte = 0;
}

void CBTInfo::AddToTest(LPCVOID pInput, uint32_t nLength)
{
	if ( nLength == 0 ) return;

	assert( IsAvailable() );
	assert( m_pBlockBTH != NULL );
	assert( m_nTestByte + nLength <= m_nBlockSize );

	m_pTestSHA1.Add( pInput, nLength );
	m_nTestByte += nLength;
}

BOOL CBTInfo::FinishBlockTest(uint32_t nBlock)
{
	assert( IsAvailable() );

	if ( m_pBlockBTH == NULL || nBlock >= m_nBlockCount )
		 return FALSE;

	Hashes::BtHash oBTH;
	m_pTestSHA1.Finish();
	m_pTestSHA1.GetHash( &oBTH[ 0 ] );
	oBTH.validate();

	return m_pBlockBTH[ nBlock ] == oBTH;
}

//////////////////////////////////////////////////////////////////////
// CBTInfo tracker handling


void CBTInfo::SetTrackerSucceeded(uint64_t tNow)
{
	// Check that there should be a tracker
	if ( m_oTrackers.empty() )
		return;

	assert( m_nTrackerIndex >= 0 && m_nTrackerIndex < m_oTrackers.size() );

	// Set the current tracker's success time
	m_oTrackers[ m_nTrackerIndex ].m_tLastSuccess = tNow;

	// Reset the failure count
	m_oTrackers[ m_nTrackerIndex ].m_nFailures = 0;
}

void CBTInfo::SetTrackerRetry(uint64_t tTime)
{
	// Check that there should be a tracker
	if ( ! HasTracker() )
		return;

	assert( m_nTrackerIndex >= 0 && m_nTrackerIndex < m_oTrackers.size() );

	// Set the current tracker's next allowable access attempt time
	m_oTrackers[ m_nTrackerIndex ].m_tNextTry = tTime;
}

void CBTInfo::SetTrackerNext(uint64_t tTime)
{
	if ( m_oTrackers.empty() )
	{
		m_nTrackerMode = tNull;
		m_nTrackerIndex = -1;
		return;
	}

	if ( m_nTrackerMode == tNull || m_nTrackerMode == tSingle )
		return;

	// Make sure this is a multitracker torrent
	if ( m_oTrackers.size() < 2 )
	{
		m_nTrackerMode = tSingle;
		m_nTrackerIndex = 0;
		return;
	}

	// Get current time
	if ( !tTime )
		tTime = uv_hrtime();

	// Set current mode to searching
	m_nTrackerMode = tMultiFinding;

	// Start with the first tracker in the list
	m_nTrackerIndex = 0;

	// Search through the list for an available tracker or the first one that
	// will become available
	for ( int32_t nTracker = 0; nTracker < m_oTrackers.size(); ++nTracker )
	{
		// Get the next tracker in the list
		CBTTracker& oTracker = m_oTrackers[ nTracker ];

		// If it's available, reset the retry time
		if ( oTracker.m_tNextTry < tTime )
			oTracker.m_tNextTry = 0;

		// If this tracker will become available before the current one, make
		// it the current tracker
		if ( m_oTrackers[ m_nTrackerIndex ].m_tNextTry > oTracker.m_tNextTry )
			m_nTrackerIndex = nTracker;
	}
}

uint32_t CBTInfo::GetTrackerFailures() const
{
	if ( ! HasTracker() )
		return 0;

	assert( m_nTrackerIndex >= 0 && m_nTrackerIndex < m_oTrackers.size() );

	// Return the # of failures
	return m_oTrackers[ m_nTrackerIndex ].m_nFailures;
}

std::wstring CBTInfo::GetTrackerAddress(int32_t nTrackerIndex) const
{
	if ( m_oTrackers.empty() )
		return std::wstring();

	if ( nTrackerIndex == -1 )
		nTrackerIndex = m_nTrackerIndex;

	if ( nTrackerIndex == -1 )
		return std::wstring();

	assert( nTrackerIndex >= 0 && nTrackerIndex < m_oTrackers.size() );

	return m_oTrackers[ nTrackerIndex ].m_sAddress;
}



uint64_t CBTInfo::GetTrackerNextTry() const
{
	if ( ! HasTracker() )
		return (uint64_t)-1;

	assert( m_nTrackerIndex >= 0 && m_nTrackerIndex < m_oTrackers.size() );

	return m_oTrackers[ m_nTrackerIndex ].m_tNextTry;
}

void CBTInfo::OnTrackerFailure()
{
	if ( ! HasTracker() )
		return;

	assert( m_nTrackerIndex >= 0 && m_nTrackerIndex < m_oTrackers.size() );

	m_oTrackers[ m_nTrackerIndex ].m_nFailures++;
}

void CBTInfo::SetTracker(const std::wstring& sTracker)
{
	m_nTrackerIndex = AddTracker( CBTTracker( sTracker.c_str() ) );
}

void CBTInfo::SetNode(const std::wstring& sNode)
{
	m_oNodes.push_back( sNode );
}

void CBTInfo::SetTrackerMode(int32_t nTrackerMode)
{
	// Check it's valid
	INT_PTR nCount = m_oTrackers.size();
	if ( ( nTrackerMode == CBTInfo::tMultiFound		&& nCount > 1 ) ||
		 ( nTrackerMode == CBTInfo::tMultiFinding	&& nCount > 1 ) ||
		 ( nTrackerMode == CBTInfo::tSingle			&& nCount > 0 ) ||
		   nTrackerMode == CBTInfo::tNull )
	{
		m_nTrackerMode = nTrackerMode;

		if ( nTrackerMode == CBTInfo::tNull )
			m_nTrackerIndex = -1;
		else if ( m_nTrackerIndex == -1 )
			SetTrackerNext();
	}
}

int32_t CBTInfo::AddTracker(const CBTTracker& oTracker)
{
	for ( int32_t i = 0; i < (int32_t)m_oTrackers.size(); ++i )
		if ( m_oTrackers[ i ].Equals( oTracker ) )
			// Already have
			return i;

	m_oTrackers.push_back( oTracker );
	return (int32_t)m_oTrackers.size() - 1;
}

//////////////////////////////////////////////////////////////////////
// 默认 Tracker 列表：AppData/Tracker.txt，每行一个 http/https/udp URL

void LoadDefaultTrackers(CBTInfo& pTorrent)
{
	if ( pTorrent.HasTracker() )
		return;

	const std::wstring sPath = GetShareazaAppDataPath() + L"\\Tracker.txt";
	std::ifstream oFile( sPath.c_str() );
	if ( ! oFile.is_open() )
		return;

	int32_t nAdded = 0;
	std::string sLine;
	while ( std::getline( oFile, sLine ) )
	{
		const size_t nFirst = sLine.find_first_not_of( " \t\r\n" );
		if ( nFirst == std::string::npos ) continue;
		const size_t nLast = sLine.find_last_not_of( " \t\r\n" );
		const std::string sTrim = sLine.substr( nFirst, nLast - nFirst + 1 );
		if ( sTrim.empty() || sTrim[ 0 ] == '#' ) continue;
		if ( sTrim.compare( 0, 7, "http://" ) != 0 &&
			 sTrim.compare( 0, 8, "https://" ) != 0 &&
			 sTrim.compare( 0, 6, "udp://" ) != 0 ) continue;

		const int32_t nBefore = pTorrent.GetTrackerCount();
		pTorrent.AddTracker( CBTInfo::CBTTracker( UTF8Decode( sTrim ).c_str() ) );
		if ( pTorrent.GetTrackerCount() > nBefore )
			++nAdded;
	}

	if ( nAdded > 0 )
	{
		pTorrent.SetTrackerMode( CBTInfo::tMultiFinding );
		wprintf( L"[BT] Loaded %i default tracker(s) from %s\n", nAdded, sPath.c_str() );
	}
}


std::wstring CBTInfo::GetTrackerHash() const
{
	// Get concatenated tracker URLs list sorted in alphabetical order
	string_set oAddr;
	int32_t nCount = (int32_t)m_oTrackers.size();
	for ( int32_t i = 0; i < nCount; ++i )
		oAddr.insert( m_oTrackers[ i ].m_sAddress );
	std::string sAddress;
	for( string_set::const_iterator i = oAddr.begin(); i != oAddr.end(); ++i )
		sAddress += AnsiEncode(i->c_str());

	// Get SHA1 of it
	CSHA oSHA;
	oSHA.Add( sAddress.c_str(), sAddress.length() );
	oSHA.Finish();

	Hashes::Sha1Hash oSHA1;
	oSHA.GetHash( &oSHA1[ 0 ] );
	oSHA1.validate();

	// Return hex-encoded hash
	return oSHA1.toString< Hashes::base16Encoding >();
}

BOOL CBTInfo::IsZeroBlock(uint32_t nBlock) const
{
	if ( m_pBlockBTH == NULL || nBlock >= m_nBlockCount )
		return FALSE;

	static const uint32_t ZeroHash[22][5] = {
		// Hash: 897256B6709E1A4DA9DABA92B6BDE39CCFCCD8C1       Size: 16384
		{ 0xB6567289, 0x4D1A9E70, 0x92BADAA9, 0x9CE3BDB6, 0xC1D8CCCF },
		// Hash: 5188431849B4613152FD7BDBA6A3FF0A4FD6424B       Size: 32768
		{ 0x18438851, 0x3161B449, 0xDB7BFD52, 0x0AFFA3A6, 0x4B42D64F },
		// Hash: 1ADC95BEBE9EEA8C112D40CD04AB7A8D75C4F961       Size: 65536
		{ 0xBE95DC1A, 0x8CEA9EBE, 0xCD402D11, 0x8D7AAB04, 0x61F9C475 },
		// Hash: 67DFD19F3EB3649D6F3F6631E44D0BD36B8D8D19       Size: 131072
		{ 0x9FD1DF67, 0x9D64B33E, 0x31663F6F, 0xD30B4DE4, 0x198D8D6B },
		// Hash: 2E000FA7E85759C7F4C254D4D9C33EF481E459A7       Size: 262144
		{ 0xA70F002E, 0xC75957E8, 0xD454C2F4, 0xF43EC3D9, 0xA759E481 },
		// Hash: 6A521E1D2A632C26E53B83D2CC4B0EDECFC1E68C       Size: 524288
		{ 0x1D1E526A, 0x262C632A, 0xD2833BE5, 0xDE0E4BCC, 0x8CE6C1CF },
		// Hash: 3B71F43FF30F4B15B5CD85DD9E95EBC7E84EB5A3       Size: 1048576
		{ 0x3FF4713B, 0x154B0FF3, 0xDD85CDB5, 0xC7EB959E, 0xA3B54EE8 },
		// Hash: 7D76D48D64D7AC5411D714A4BB83F37E3E5B8DF6       Size: 2097152
		{ 0x8DD4767D, 0x54ACD764, 0xA414D711, 0x7EF383BB, 0xF68D5B3E },
		// Hash: 2BCCBD2F38F15C13EB7D5A89FD9D85F595E23BC3       Size: 4194304
		{ 0x2FBDCC2B, 0x135CF138, 0x895A7DEB, 0xF5859DFD, 0xC33BE295 },
		// Hash: 5FDE1CCE603E6566D20DA811C9C8BCCCB044D4AE       Size: 8388608
		{ 0xCE1CDE5F, 0x66653E60, 0x11A80DD2, 0xCCBCC8C9, 0xAED444B0 },
		// Hash: 3B4417FC421CEE30A9AD0FD9319220A8DAE32DA2       Size: 16777216
		{ 0xFC17443B, 0x30EE1C42, 0xD90FADA9, 0xA8209231, 0xA22DE3DA },
		// Hash: 57B587E1BF2D09335BDAC6DB18902D43DFE76449       Size: 33554432
		{ 0xE187B557, 0x33092DBF, 0xDBC6DA5B, 0x432D9018, 0x4964E7DF },
		// Hash: 44FAC4BEDDE4DF04B9572AC665D3AC2C5CD00C7D       Size: 67108864
		{ 0xBEC4FA44, 0x04DFE4DD, 0xC62A57B9, 0x2CACD365, 0x7D0CD05C },
		// Hash: BA713B819C1202DCB0D178DF9D2B3222BA1BBA44       Size: 134217728
		{ 0x813B71BA, 0xDC02129C, 0xDF78D1B0, 0x22322B9D, 0x44BA1BBA },
		// Hash: 7B91DBDC56C5781EDF6C8847B4AA6965566C5C75       Size: 268435456
		{ 0xDCDB917B, 0x1E78C556, 0x47886CDF, 0x6569AAB4, 0x755C6C56 },
		// Hash: 5B088492C9F4778F409B7AE61477DEC124C99033       Size: 536870912
		{ 0x9284085B, 0x8F77F4C9, 0xE67A9B40, 0xC1DE7714, 0x3390C924 },
		// Hash: 2A492F15396A6768BCBCA016993F4B4C8B0B5307       Size: 1073741824
		{ 0x152F492A, 0x68676A39, 0x16A0BCBC, 0x4C4B3F99, 0x07530B8B },
		// Hash: 91D50642DD930E9542C39D36F0516D45F4E1AF0D       Size: 2147483648
		{ 0x4206D591, 0x950E93DD, 0x369DC342, 0x456D51F0, 0x0DAFE1F4 },
		// Hash: 1BF99EE9F374E58E201E4DDA4F474E570EB77229       Size: 4294967296
		{ 0xE99EF91B, 0x8EE574F3, 0xDA4D1E20, 0x574E474F, 0x2972B70E },
		// Hash: BCC8C0CA9E402EEE924A6046966D18B1F66EB577       Size: 8589934592
		{ 0xCAC0C8BC, 0xEE2E409E, 0x46604A92, 0xB1186D96, 0x77B56EF6 },
		// Hash: DC44DD38511BD6D1233701D63C15B87D0BD9F3A5       Size: 17179869184
		{ 0x38DD44DC, 0xD1D61B51, 0xD6013723, 0x7DB8153C, 0xA5F3D90B },
		// Hash: 7FFB233B3B2806328171FB8B5C209F48DC095B72       Size: 34359738368
		{ 0x3B23FB7F, 0x3206283B, 0x8BFB7181, 0x489F205C, 0x725B09DC }
	};

	int32_t i = 0;
	for(; m_nBlockSize > ( (uint64_t) 16384 << i ); i++)
		if ( i > 21 )
			return FALSE;

	return memcmp( &m_pBlockBTH[ nBlock ], ZeroHash[ i ], sizeof( ZeroHash[ i ] ) ) == 0;
}

//////////////////////////////////////////////////////////////////////
// CBTInfo::CBTTracker construction

CBTInfo::CBTTracker::CBTTracker(const wchar_t* szAddress, INT nTier)
	: m_sAddress		( szAddress ? szAddress : L"" )
	, m_tLastAccess		( 0 )
	, m_tLastSuccess	( 0 )
	, m_tNextTry		( 0 )
	, m_nFailures		( 0 )
	, m_nTier			( nTier )
	, m_nType			( 0 )
{
}

CBTInfo::CBTTracker::CBTTracker(const CBTTracker& oSource)
	: m_sAddress		( oSource.m_sAddress )
	, m_tLastAccess		( oSource.m_tLastAccess )
	, m_tLastSuccess	( oSource.m_tLastSuccess )
	, m_tNextTry		( oSource.m_tNextTry )
	, m_nFailures		( oSource.m_nFailures )
	, m_nTier			( oSource.m_nTier )
	, m_nType			( oSource.m_nType )
{
}

CBTInfo::CBTTracker& CBTInfo::CBTTracker::Assign(const CBTTracker& oSource)
{
	m_sAddress			= oSource.m_sAddress;
	m_tLastAccess		= oSource.m_tLastAccess;
	m_tLastSuccess		= oSource.m_tLastSuccess;
	m_tNextTry			= oSource.m_tNextTry;
	m_nFailures			= oSource.m_nFailures;
	m_nTier				= oSource.m_nTier;
	m_nType				= oSource.m_nType;

	return *this;
}

bool CBTInfo::CBTTracker::Equals(const CBTTracker& oSource)
{
	return ( m_sAddress == oSource.m_sAddress );
}

//////////////////////////////////////////////////////////////////////
// CBTInfo::CBTTracker serialize



//////////////////////////////////////////////////////////////////////
// CBTInfo XML persistence

static void PutHashArray(tinyxml2::XMLElement* pElem, const char* pszName,
	const Hashes::BtPureHash* pHashes, uint32_t nCount)
{
	if ( pHashes == NULL || nCount == 0 )
		return;

	const size_t nStride = Hashes::BtPureHash::byteCount;
	std::vector< uint8_t > oData( (size_t)nCount * nStride );

	for ( uint32_t i = 0 ; i < nCount ; i++ )
		memcpy( &oData[ i * nStride ], &*pHashes[ i ].begin(), nStride );

	(pElem)->SetAttribute( pszName, Conv::Base64Encode( &oData[0], oData.size() ).c_str() );
}

static bool GetHashArray(const tinyxml2::XMLElement* pElem, const char* pszName,
	Hashes::BtPureHash* pHashes, uint32_t nCount)
{
	std::vector< uint8_t > oData;
	if ( ! Conv::Base64Decode( (pElem)->Attribute( pszName ), oData ) )
		return false;

	const size_t nStride = Hashes::BtPureHash::byteCount;
	if ( oData.size() != (size_t)nCount * nStride )
		return false;

	for ( uint32_t i = 0 ; i < nCount ; i++ )
		memcpy( &*pHashes[ i ].begin(), &oData[ i * nStride ], nStride );

	return true;
}

void CBTInfo::ToXML(tinyxml2::XMLElement* pNode)
{
	if ( ! m_oBTH )
		return;

	if ( m_oBTH ) (pNode)->SetAttribute( "infoHash", Conv::Utf8( (m_oBTH).toString< Hashes::base16Encoding >() ).c_str() );
	(pNode)->SetAttribute( "size", (uint64_t)(m_nSize) );
	(pNode)->SetAttribute( "blockSize", (uint32_t)m_nBlockSize );
	(pNode)->SetAttribute( "blockCount", (uint32_t)m_nBlockCount );

	PutHashArray( pNode, "pieces", m_pBlockBTH, m_nBlockCount );

	(pNode)->SetAttribute( "totalUpload", (uint64_t)(m_nTotalUpload) );
	(pNode)->SetAttribute( "totalDownload", (uint64_t)(m_nTotalDownload) );
	{ std::string strVal = Conv::Utf8( m_sName ); if ( !strVal.empty() ) (pNode)->SetAttribute( "name", strVal.c_str() ); };
	(pNode)->SetAttribute( "encoding", m_nEncoding );
	{ std::string strVal = Conv::Utf8( m_sComment ); if ( !strVal.empty() ) (pNode)->SetAttribute( "comment", strVal.c_str() ); };
	(pNode)->SetAttribute( "creationDate", (uint32_t)m_tCreationDate );
	{ std::string strVal = Conv::Utf8( m_sCreatedBy ); if ( !strVal.empty() ) (pNode)->SetAttribute( "createdBy", strVal.c_str() ); };
	(pNode)->SetAttribute( "private", m_bPrivate != FALSE );

	if ( ! m_pFiles.empty() )
	{
		tinyxml2::XMLElement* pFiles = (pNode)->InsertNewChildElement( "files" );

		for ( auto it = m_pFiles.begin() ; it != m_pFiles.end() ; ++it )
		{
			CBTFile* pFile = *it;
			tinyxml2::XMLElement* pFileElem = (pFiles)->InsertNewChildElement( "file" );

			(pFileElem)->SetAttribute( "size", (uint64_t)(pFile->m_nSize) );
			{ std::string strVal = Conv::Utf8( pFile->m_sPath ); if ( !strVal.empty() ) (pFileElem)->SetAttribute( "path", strVal.c_str() ); };
			{ std::string strVal = Conv::Utf8( pFile->m_sName ); if ( !strVal.empty() ) (pFileElem)->SetAttribute( "name", strVal.c_str() ); };
			if ( pFile->m_oSHA1 ) (pFileElem)->SetAttribute( "sha1", Conv::Utf8( (pFile->m_oSHA1).toString< Hashes::base16Encoding >() ).c_str() );
			if ( pFile->m_oED2K ) (pFileElem)->SetAttribute( "ed2k", Conv::Utf8( (pFile->m_oED2K).toString< Hashes::base16Encoding >() ).c_str() );
			if ( pFile->m_oTiger ) (pFileElem)->SetAttribute( "tiger", Conv::Utf8( (pFile->m_oTiger).toString< Hashes::base16Encoding >() ).c_str() );
			if ( pFile->m_oMD5 ) (pFileElem)->SetAttribute( "md5", Conv::Utf8( (pFile->m_oMD5).toString< Hashes::base16Encoding >() ).c_str() );
		}
	}

	(pNode)->SetAttribute( "trackerIndex", m_nTrackerIndex );
	(pNode)->SetAttribute( "trackerMode", m_nTrackerMode );

	if ( ! m_oTrackers.empty() )
	{
		tinyxml2::XMLElement* pTrackers = (pNode)->InsertNewChildElement( "trackers" );

		for ( auto it = m_oTrackers.begin() ; it != m_oTrackers.end() ; ++it )
		{
			const CBTTracker& oTracker = *it;
			tinyxml2::XMLElement* pTracker = (pTrackers)->InsertNewChildElement( "tracker" );

			{ std::string strVal = Conv::Utf8( oTracker.m_sAddress ); if ( !strVal.empty() ) (pTracker)->SetAttribute( "address", strVal.c_str() ); };
			(pTracker)->SetAttribute( "lastAccess", (uint32_t)oTracker.m_tLastAccess );
			(pTracker)->SetAttribute( "lastSuccess", (uint32_t)oTracker.m_tLastSuccess );
			(pTracker)->SetAttribute( "nextTry", (uint32_t)oTracker.m_tNextTry );
			(pTracker)->SetAttribute( "failures", (uint32_t)oTracker.m_nFailures );
			(pTracker)->SetAttribute( "tier", oTracker.m_nTier );
			(pTracker)->SetAttribute( "type", oTracker.m_nType );
		}
	}

	if ( m_pSource.m_nLength && m_nInfoSize )
	{
		tinyxml2::XMLElement* pSource = (pNode)->InsertNewChildElement( "source" );
		(pSource)->SetAttribute( "length", (uint32_t)m_pSource.m_nLength );
		(pSource)->SetAttribute( "data", Conv::Base64Encode( m_pSource.m_pBuffer, m_pSource.m_nLength ).c_str() );
		(pSource)->SetAttribute( "infoStart", (uint32_t)m_nInfoStart );
		(pSource)->SetAttribute( "infoSize", (uint32_t)m_nInfoSize );
	}
}

bool CBTInfo::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == NULL )
		return false;

	{ const char* pszHash = (pNode)->Attribute( "infoHash" ); if ( pszHash && *pszHash ) (m_oBTH).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };
	if ( ! m_oBTH )
		return true;

	m_nSize = (pNode)->Unsigned64Attribute( "size" );
	m_nBlockSize = (uint32_t)(pNode)->UnsignedAttribute( "blockSize" );
	m_nBlockCount = (uint32_t)(pNode)->UnsignedAttribute( "blockCount" );

	if ( m_nBlockCount )
	{
		m_pBlockBTH = new Hashes::BtPureHash[ m_nBlockCount ];
		if ( m_pBlockBTH == NULL )
			RazaThrowUserException();

		if ( ! GetHashArray( pNode, "pieces", m_pBlockBTH, m_nBlockCount ) )
			return false;
	}

	m_nTotalUpload = (pNode)->Unsigned64Attribute( "totalUpload" );
	m_nTotalDownload = (pNode)->Unsigned64Attribute( "totalDownload" );
	m_sName = Conv::Wide( (pNode)->Attribute( "name" ) );
	m_nEncoding = (uint32_t)(pNode)->UnsignedAttribute( "encoding" );
	m_sComment = Conv::Wide( (pNode)->Attribute( "comment" ) );
	m_tCreationDate = (uint32_t)(pNode)->UnsignedAttribute( "creationDate" );
	m_sCreatedBy = Conv::Wide( (pNode)->Attribute( "createdBy" ) );
	m_bPrivate = (pNode)->BoolAttribute( "private", false ) ? TRUE : FALSE;

	if ( const tinyxml2::XMLElement* pFiles = (pNode)->FirstChildElement( "files" ) )
	{
		QWORD nOffset = 0;

		for ( const tinyxml2::XMLElement* pFileElem = pFiles->FirstChildElement( "file" ) ;
			pFileElem != NULL ; pFileElem = pFileElem->NextSiblingElement( "file" ) )
		{
			CBTFile* pBTFile = new CBTFile( this );
			if ( ! pBTFile )
				RazaThrowUserException();

			pBTFile->m_nSize = (pFileElem)->Unsigned64Attribute( "size" );
			pBTFile->m_sPath = Conv::Wide( (pFileElem)->Attribute( "path" ) );
			pBTFile->m_sName = Conv::Wide( (pFileElem)->Attribute( "name" ) );
			{ const char* pszHash = (pFileElem)->Attribute( "sha1" ); if ( pszHash && *pszHash ) (pBTFile->m_oSHA1).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };
			{ const char* pszHash = (pFileElem)->Attribute( "ed2k" ); if ( pszHash && *pszHash ) (pBTFile->m_oED2K).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };
			{ const char* pszHash = (pFileElem)->Attribute( "tiger" ); if ( pszHash && *pszHash ) (pBTFile->m_oTiger).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };
			{ const char* pszHash = (pFileElem)->Attribute( "md5" ); if ( pszHash && *pszHash ) (pBTFile->m_oMD5).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };

			pBTFile->m_nOffset = nOffset;
			nOffset += pBTFile->m_nSize;

			m_pFiles.push_back( pBTFile );
		}
	}

	m_nTrackerIndex = (int32_t)(pNode)->IntAttribute( "trackerIndex" );
	m_nTrackerMode = (int32_t)(pNode)->IntAttribute( "trackerMode" );

	if ( const tinyxml2::XMLElement* pTrackers = (pNode)->FirstChildElement( "trackers" ) )
	{
		for ( const tinyxml2::XMLElement* pTrackerElem = pTrackers->FirstChildElement( "tracker" ) ;
			pTrackerElem != NULL ; pTrackerElem = pTrackerElem->NextSiblingElement( "tracker" ) )
		{
			CBTTracker oTracker;
			oTracker.m_sAddress = Conv::Wide( (pTrackerElem)->Attribute( "address" ) );
			oTracker.m_tLastAccess = (uint32_t)(pTrackerElem)->UnsignedAttribute( "lastAccess" );
			oTracker.m_tLastSuccess = (uint32_t)(pTrackerElem)->UnsignedAttribute( "lastSuccess" );
			oTracker.m_tNextTry = (uint32_t)(pTrackerElem)->UnsignedAttribute( "nextTry" );
			oTracker.m_nFailures = (uint32_t)(pTrackerElem)->UnsignedAttribute( "failures" );
			oTracker.m_nTier = (int32_t)(pTrackerElem)->IntAttribute( "tier" );
			oTracker.m_nType = (int32_t)(pTrackerElem)->IntAttribute( "type" );
			AddTracker( oTracker );
		}
	}

	if ( const tinyxml2::XMLElement* pSource = (pNode)->FirstChildElement( "source" ) )
	{
		uint32_t nLength = (uint32_t)(pSource)->UnsignedAttribute( "length" );
		if ( nLength )
		{
			std::vector< uint8_t > oData;
			if ( ! Conv::Base64Decode( (pSource)->Attribute( "data" ), oData ) || oData.size() < nLength )
				return false;

			if ( m_pSource.EnsureBuffer( nLength ) )
			{
				memcpy( m_pSource.m_pBuffer, &oData[0], nLength );
				m_pSource.m_nLength = nLength;
				m_nInfoStart = (uint32_t)(pSource)->UnsignedAttribute( "infoStart" );
				m_nInfoSize = (uint32_t)(pSource)->UnsignedAttribute( "infoSize" );
			}
		}
	}

	SetTrackerNext();

	return true;
}
