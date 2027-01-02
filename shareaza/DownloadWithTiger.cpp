#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Download.h"
#include "Downloads.h"
#include "DownloadTransfer.h"
#include "DownloadSource.h"
#include "DownloadWithTiger.h"
#include "FragmentedFile.h"
#include "HashDatabase.h"

#include "Neighbours.h"
#include "Transfers.h"
#include "Library.h"
#include "SharedFile.h"
#include "BTInfo.h"
#include <tinyxml2.h>
#include "ValueConv.h"
#include <memory>

//////////////////////////////////////////////////////////////////////
// CDownloadWithTiger construction

CDownloadWithTiger::CDownloadWithTiger()
	: m_pTigerBlock		( nullptr )
	, m_nTigerBlock		( 0ul )
	, m_nTigerSize		( 0ul )
	, m_nTigerSuccess	( 0ul )
	, m_pHashsetBlock	( nullptr )
	, m_nHashsetBlock	( 0ul )
	, m_nHashsetSuccess	( 0ul )
	, m_nVerifyCookie	( 0ul )
	, m_nVerifyHash		( HASH_NULL )
	, m_nVerifyBlock	( ~0ul )
	, m_nVerifyOffset	( 0ul )
	, m_nVerifyLength	( 0ul )
	, m_nWFLCookie		( SIZE_UNKNOWN )
	, m_oWFLCache		( 0 )
{
}

CDownloadWithTiger::~CDownloadWithTiger()
{
	delete [] m_pHashsetBlock;
	delete [] m_pTigerBlock;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTiger informational access

uint32_t CDownloadWithTiger::GetVerifyLength(PROTOCOLID nProtocol, int32_t nHash) const
{
	std::lock_guard< decltype(m_pTigerSection) > oLock( m_pTigerSection );

	if ( nHash == HASH_NULL )
	{
		if ( nProtocol == PROTOCOL_BT && IsTorrentSet() )
			return m_nTorrentSize;
		else if ( nProtocol == PROTOCOL_ED2K && IsHashsetSet() )
			return ED2K_PART_SIZE;
		else if ( IsTigerSet() )
			return m_nTigerSize;
	}
	else if ( nHash == HASH_TIGERTREE && IsTigerSet() )
	{
		return m_nTigerSize;
	}
	else if ( nHash == HASH_ED2K && IsHashsetSet() )
	{
		return ED2K_PART_SIZE;
	}
	else if ( nHash == HASH_TORRENT && IsTorrentSet() )
	{
		return m_nTorrentSize;
	}

	return 0;
}

bool CDownloadWithTiger::IsFullyVerified() const
{
	std::lock_guard< decltype(m_pTigerSection) > oLock( m_pTigerSection );

	// Quick check
	if ( ( m_nTorrentBlock && m_nTorrentSuccess >= m_nTorrentBlock ) ||
		 ( m_nTigerBlock   && m_nTigerSuccess   >= m_nTigerBlock   ) ||
		 ( m_nHashsetBlock && m_nHashsetSuccess >= m_nHashsetBlock ) )
		 return true;

	if ( ! IsComplete() )
		// Completed only
		return false;

	// Full check
	bool bAvailable = false;
	Fragments::List oList = GetFullFragmentList();

	if ( IsTorrentSet() )
	{
		for ( uint32_t i = 0 ; i < m_nTorrentBlock; i++ )
		{
			if ( m_pTorrentBlock[ i ] == TRI_TRUE )
			{
				uint64_t nOffset = i * (uint64_t)m_nTorrentSize;
				oList.erase( Fragments::Fragment( nOffset,
					std::min( nOffset + m_nTorrentSize, m_nSize ) ) );
			}
		}
		if ( oList.empty() )
			// No unverified parts left
			return true;

		bAvailable = true;
	}

	if ( IsTigerSet() && Settings.Downloads.VerifyTiger )
	{
		for ( uint32_t i = 0 ; i < m_nTigerBlock; i++ )
		{
			if ( m_pTigerBlock[ i ] == TRI_TRUE )
			{
				uint64_t nOffset = i * (uint64_t)m_nTigerSize;
				oList.erase( Fragments::Fragment( nOffset,
					std::min( nOffset + m_nTigerSize, m_nSize ) ) );
			}
		}
		if ( oList.empty() )
			// No unverified parts left
			return true;

		bAvailable = true;
	}

	if ( IsHashsetSet() && Settings.Downloads.VerifyED2K )
	{
		for ( uint32_t i = 0 ; i < m_nHashsetBlock; i++ )
		{
			if ( m_pHashsetBlock[ i ] == TRI_TRUE )
			{
				uint64_t nOffset = i * (uint64_t)ED2K_PART_SIZE;
				oList.erase( Fragments::Fragment( nOffset,
					std::min( nOffset + ED2K_PART_SIZE, m_nSize ) ) );
			}
		}
		if ( oList.empty() )
			// No unverified parts left
			return true;

		bAvailable = true;
	}

	// Allow unverified downloads without hashes i.e. pure HTTP, FTP
	return ! bAvailable;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTiger tiger-tree access

bool CDownloadWithTiger::NeedTigerTree() const
{
	std::lock_guard< decltype(m_pTigerSection) > oLock( m_pTigerSection );

	return ( m_nSize < SIZE_UNKNOWN && m_pTigerTree.IsAvailable() == false );
}

bool CDownloadWithTiger::SetTigerTree(uint8_t* pTiger, uint32_t nTiger, bool bLevel1)
{
	std::lock_guard< decltype(m_pTigerSection) > oLock( m_pTigerSection );

	if ( m_nSize == SIZE_UNKNOWN )
		return false;

	if ( m_pTigerTree.IsAvailable() )
		return true;

	uint32_t nHeight = Settings.Library.TigerHeight;

	if ( ! ( bLevel1 ?
		m_pTigerTree.FromBytesLevel1( pTiger, nTiger, m_nSize ) :
		m_pTigerTree.FromBytes( pTiger, nTiger, nHeight, m_nSize ) ) )
	{
		return false;
	}

	Hashes::TigerHash oRoot;
	m_pTigerTree.GetRoot( &oRoot[ 0 ] );
	oRoot.validate();

	if ( validAndUnequal( m_oTiger, oRoot ) )
	{
		m_pTigerTree.Clear();
		return false;
	}
	else if ( ! m_oTiger )
	{
		m_oTiger = oRoot;
	}

	m_nTigerSize	= m_pTigerTree.GetBlockLength();
	m_nTigerBlock	= m_pTigerTree.GetBlockCount();
	m_pTigerBlock	= new uint8_t[ m_nTigerBlock ];

	std::memset( m_pTigerBlock, 0,  sizeof(uint8_t) * m_nTigerBlock );

	SetModified();

	return true;
}

const CTigerTree* CDownloadWithTiger::GetTigerTree() const
{
	std::lock_guard< decltype(m_pTigerSection) > oLock( m_pTigerSection );

	return m_pTigerTree.IsAvailable() ? &m_pTigerTree : nullptr;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTiger eDonkey2000 hashset access

bool CDownloadWithTiger::NeedHashset() const
{
	std::lock_guard< decltype(m_pTigerSection) > oLock( m_pTigerSection );

	return ( m_nSize < SIZE_UNKNOWN && m_pHashset.IsAvailable() == false );
}

bool CDownloadWithTiger::SetHashset(uint8_t* pSource, uint32_t nSource)
{
	std::lock_guard< decltype(m_pTigerSection) > oLock( m_pTigerSection );

	if ( m_nSize == SIZE_UNKNOWN ) return false;
	if ( m_pHashset.IsAvailable() ) return true;

	if ( nSource == 0 && m_oED2K )
	{
		m_pHashset.FromRoot( &m_oED2K[ 0 ] );
	}
	else if ( m_pHashset.FromBytes( pSource, nSource, m_nSize ) )
	{
		Hashes::Ed2kHash oRoot;
		m_pHashset.GetRoot( &oRoot[ 0 ] );
		oRoot.validate();

		if ( validAndUnequal( m_oED2K, oRoot ) )
		{
			m_pHashset.Clear();
			return false;
		}
		else if ( ! m_oED2K )
		{
			m_oED2K = oRoot;
		}
	}
	else
	{
		return false;
	}

	m_nHashsetBlock	= m_pHashset.GetBlockCount();
	m_pHashsetBlock	= new uint8_t[ m_nHashsetBlock ];

	std::memset( m_pHashsetBlock, 0,  sizeof(uint8_t) * m_nHashsetBlock );

	SetModified();

	Neighbours.SendDonkeyDownload( this );

	return true;
}

const CED2K* CDownloadWithTiger::GetHashset() const
{
	std::lock_guard< decltype(m_pTigerSection) > oLock( m_pTigerSection );

	return m_pHashset.IsAvailable() ? &m_pHashset : nullptr;
}

bool CDownloadWithTiger::RunMergeFile(const wchar_t* szFilename, bool bMergeValidation, const Fragments::List& oMissedGaps, CDownloadTask* pTask)
{
	uv_file hSource;
	{ uv_fs_t oFs27 = {}; hSource = uv_fs_open( nullptr, &oFs27, RazaUtf16ToUtf8( szFilename ).c_str(), UV_FS_O_RDONLY, 0644, nullptr ); uv_fs_req_cleanup( &oFs27 ); }
	VerifyFileAccess( hSource, szFilename );
	if ( hSource == -1 )
	{
		// Source file open error
		return false;
	}

	int64_t nSourceLength;
	{ uv_fs_t oFs28 = {}; const int nRes28 = uv_fs_fstat( nullptr, &oFs28, hSource, nullptr ); nSourceLength = nRes28 < 0 ? -1 : static_cast< int64_t >( oFs28.statbuf.st_size ); uv_fs_req_cleanup( &oFs28 ); }
	const uint64_t qwSourceLength = nSourceLength > 0 ? static_cast< uint64_t >( nSourceLength ) : 0;
	if ( ! qwSourceLength )
	{
		// Empty source file
		{ uv_fs_t oFs29 = {}; if ( (hSource) >= 0 ) { uv_fs_close( nullptr, &oFs29, hSource, nullptr ); uv_fs_req_cleanup( &oFs29 ); } }
		return true;
	}

	if ( bMergeValidation && NeedTigerTree() && NeedHashset() && ! IsTorrent() )
	{
		// No hashsets
		{ uv_fs_t oFs30 = {}; if ( (hSource) >= 0 ) { uv_fs_close( nullptr, &oFs30, hSource, nullptr ); uv_fs_req_cleanup( &oFs30 ); } }
		return true;
	}

	if ( ! static_cast< CDownload* >( this )->PrepareFile() )
	{
		// Destination file open error
		{ uv_fs_t oFs31 = {}; if ( (hSource) >= 0 ) { uv_fs_close( nullptr, &oFs31, hSource, nullptr ); uv_fs_req_cleanup( &oFs31 ); } }
		return false;
	}

	Fragments::List oList( GetEmptyFragmentList() );
	if ( ! oMissedGaps.empty() )
	{
		Fragments::List::const_iterator pItr = oMissedGaps.begin();
		const Fragments::List::const_iterator pEnd = oMissedGaps.end();
		for ( ; pItr != pEnd ; ++pItr )
			oList.erase( *pItr );
	}

	if ( ! oList.size() )
	{
		// No available fragments
		{ uv_fs_t oFs32 = {}; if ( (hSource) >= 0 ) { uv_fs_close( nullptr, &oFs32, hSource, nullptr ); uv_fs_req_cleanup( &oFs32 ); } }
		return true;
	}

	uint64_t qwSourceOffset = 0;
	if ( IsTorrent() && ! IsSingleFileTorrent() )
	{
		const std::wstring sSourceName = RazaPathFindFileName( szFilename );
		bool bFound = false;

		// Try to calculate offset of file by best fit
		uint64_t qwOffset = 0;
		for ( const CBTInfo::CBTFile* pFile : m_pTorrent.m_pFiles )
		{
			
			const std::wstring& sFileName = pFile->GetBestPath();
			if ( pFile->m_nSize == qwSourceLength && ! sFileName.empty() && RazaStrICmp( sFileName.c_str(), szFilename ) == 0 )
			{
				// Found
				bFound = true;
				qwSourceOffset = qwOffset;
				break;
			}
			qwOffset += pFile->m_nSize;
		}
		// Try to calculate offset of file by name and size comparing
		if ( ! bFound )
		{
			qwOffset = 0;
			for ( const CBTInfo::CBTFile* pFile : m_pTorrent.m_pFiles )
			{
				
				const std::wstring sFileName = RazaPathFindFileName( pFile->m_sPath.c_str() );
				if ( pFile->m_nSize == qwSourceLength && RazaStrICmp( sFileName.c_str(), sSourceName.c_str() ) == 0 )
				{
					// Found
					bFound = true;
					qwSourceOffset = qwOffset;
					break;
				}
				qwOffset += pFile->m_nSize;
			}
		}
		// Try to calculate offset of file by size only comparing
		if ( ! bFound )
		{
			qwOffset = 0;
			for ( const CBTInfo::CBTFile* pFile : m_pTorrent.m_pFiles )
			{
				
				if ( pFile->m_nSize == qwSourceLength )
				{
					// Found
					bFound = true;
					qwSourceOffset = qwOffset;
					break;
				}
				qwOffset += pFile->m_nSize;
			}
		}
	}

	const uint32_t nBufferLength = 256 * 1024;

	// Read missing file fragments from selected file
	std::vector< uint8_t > pBuf( nBufferLength );
	if ( pBuf.empty() )
	{
		{ uv_fs_t oFs33 = {}; if ( (hSource) >= 0 ) { uv_fs_close( nullptr, &oFs33, hSource, nullptr ); uv_fs_req_cleanup( &oFs33 ); } }
		return false;
	}

	Fragments::List::const_iterator pItr = oList.begin();
	const Fragments::List::const_iterator pEnd = oList.end();
	for ( ; pTask->IsThreadEnabled() && pItr != pEnd ; ++pItr )
	{
		uint64_t qwLength = pItr->end() - pItr->begin();
		uint64_t qwOffset = pItr->begin();

		// Check for overlapped fragments
		if ( qwOffset + qwLength <= qwSourceOffset ||
			 qwSourceOffset + qwSourceLength <= qwOffset )
		{
			continue;
		}

		// Calculate overlapped range end offset
		uint64_t qwEnd = std::min( qwOffset + qwLength, qwSourceOffset + qwSourceLength );

		// Calculate overlapped range start offset
		qwOffset = std::max( qwOffset, qwSourceOffset );

		// Calculate overlapped range length
		qwLength = qwEnd - qwOffset;

		// Calculate file offset if any
		uint64_t qwFileOffset = ( qwOffset > qwSourceOffset ) ? qwOffset - qwSourceOffset : 0;
		uint64_t qwReadPos = qwFileOffset;
		uint32_t dwToRead;
		while ( ( dwToRead = (uint32_t)std::min( qwLength, (uint64_t)nBufferLength ) ) != 0 && pTask->IsThreadEnabled() )
		{
			int64_t nReaded;
			{ uv_fs_t oFsM4 = {}; uv_buf_t oBufM4 = uv_buf_init( reinterpret_cast< char* >( pBuf.data() ), static_cast< unsigned int >( dwToRead ) ); nReaded = ( (hSource) < 0 || (dwToRead) == 0 ) ? -1 : uv_fs_read( nullptr, &oFsM4, hSource, &oBufM4, 1, static_cast< int64_t >( qwReadPos ), nullptr ); uv_fs_req_cleanup( &oFsM4 ); }
			if ( nReaded > 0 )
			{
				SubmitData( qwOffset, pBuf.data(), static_cast< uint64_t >( nReaded ) );

				qwReadPos += static_cast< uint64_t >( nReaded );
				qwOffset += static_cast< uint64_t >( nReaded );
				qwLength -= static_cast< uint64_t >( nReaded );
			}
			else
			{
				// File error or end of file. Not Fatal
				break;
			}
		}

		if ( bMergeValidation )
			RunValidation();

		SetModified();
	}

	{ uv_fs_t oFs34 = {}; if ( (hSource) >= 0 ) { uv_fs_close( nullptr, &oFs34, hSource, nullptr ); uv_fs_req_cleanup( &oFs34 ); } }
	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTiger run validation

void CDownloadWithTiger::RunValidation()
{
	std::unique_lock< decltype(m_pTigerSection) > oLock( m_pTigerSection, std::defer_lock );
	if ( ! oLock.try_lock_for( std::chrono::milliseconds(50) ) )
		return;

	if ( ! ( IsTigerSet() || IsHashsetSet() || IsTorrentSet() ) )
	{
		if ( IsComplete() && m_oTiger && m_bTigerTrusted )
			SetTigerTree( (uint8_t*) &*m_oTiger.begin(), m_oTiger.byteCount );
		else
		return;
	}

	if ( ! IsFileOpen() )
		return;

	if ( ( m_nVerifyHash > HASH_NULL && m_nVerifyBlock < 0xFFFFFFFF ) ||
		FindNewValidationBlock( HASH_TORRENT ) ||
		FindNewValidationBlock( HASH_TIGERTREE ) ||
		FindNewValidationBlock( HASH_ED2K ) )
	{
		ContinueValidation();
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTiger validation setup

bool CDownloadWithTiger::FindNewValidationBlock(int32_t nHash)
{
	uint32_t nBlockCount;
	uint64_t nBlockSize;
	uint8_t* pBlockPtr;

	switch ( nHash )
	{
	case HASH_TIGERTREE:
		if ( ! Settings.Downloads.VerifyTiger )
			return false;
		pBlockPtr	= m_pTigerBlock;
		nBlockCount	= m_nTigerBlock;
		nBlockSize	= m_nTigerSize;
		break;

	case HASH_ED2K:
		if ( ! Settings.Downloads.VerifyED2K )
			return false;
		pBlockPtr	= m_pHashsetBlock;
		nBlockCount	= m_nHashsetBlock;
		nBlockSize	= ED2K_PART_SIZE;
		break;

	case HASH_TORRENT:
		if ( ! Settings.Downloads.VerifyTorrent )
			return false;
		pBlockPtr	= m_pTorrentBlock;
		nBlockCount	= m_nTorrentBlock;
		nBlockSize	= m_nTorrentSize;
		break;

	default:
		return false;
	}

	if ( ! pBlockPtr || ! nBlockCount || ! nBlockSize )
		return false;

	uint32_t nTarget = 0xFFFFFFFF;

	if ( ! IsFileOpen() )
	{
		for ( uint32_t nBlock = 0 ; nBlock < nBlockCount ; nBlock ++ )
		{
			if ( static_cast< TRISTATE >( pBlockPtr[ nBlock ] ) == TRI_UNKNOWN )
			{
				nTarget = nBlock;
				break;
			}
		}
		if ( nTarget == 0xFFFFFFFF )
		{
			for ( uint32_t nBlock = 0 ; nBlock < nBlockCount ; nBlock ++ )
			{
				if ( static_cast< TRISTATE >( pBlockPtr[ nBlock ] ) == TRI_FALSE )
				{
					nTarget = nBlock;
					break;
				}
			}
		}
	}
	else
	{
		uint32_t nRetry = 0xFFFFFFFF;
		uint64_t nPrevious = 0;

		Fragments::List oList( GetEmptyFragmentList() );
		Fragments::List::const_iterator pItr = oList.begin();
		const Fragments::List::const_iterator pEnd = oList.end();
		for ( ; pItr != pEnd ; ++pItr )
		{
			if ( pItr->begin() - nPrevious >= nBlockSize )
			{
				uint64_t nBlock = ( nPrevious + nBlockSize - 1ull ) / nBlockSize;
				nPrevious = nBlockSize * nBlock + nBlockSize;

				uint64_t nFragmentBegin = pItr->begin();
				for ( ; nPrevious <= nFragmentBegin ; nBlock ++, nPrevious += nBlockSize )
				{
					if ( static_cast< TRISTATE >( pBlockPtr[ nBlock ] ) == TRI_UNKNOWN )
					{
						nTarget = (uint32_t)nBlock;
						break;
					}
					else if ( static_cast< TRISTATE >( pBlockPtr[ nBlock ] ) == TRI_FALSE &&
						nRetry == 0xFFFFFFFF )
					{
						nRetry = (uint32_t)nBlock;
					}
				}

				if ( nTarget != 0xFFFFFFFF )
					break;
			}

			nPrevious = pItr->end();
		}

		if ( m_nSize > nPrevious && nTarget == 0xFFFFFFFF )
		{
			uint64_t nBlock = ( nPrevious + nBlockSize - 1 ) / nBlockSize;
			nPrevious = nBlockSize * nBlock;

			for ( ; nPrevious < m_nSize ; nBlock ++, nPrevious += nBlockSize )
			{
				if ( static_cast< TRISTATE >( pBlockPtr[ nBlock ] ) == TRI_UNKNOWN )
				{
					nTarget = (uint32_t)nBlock;
					break;
				}
				else if ( static_cast< TRISTATE >( pBlockPtr[ nBlock ] ) == TRI_FALSE &&
					nRetry == 0xFFFFFFFF )
				{
					nRetry = (uint32_t)nBlock;
				}
			}
		}

		if ( nTarget == 0xFFFFFFFF )
			nTarget = nRetry;
	}

	if ( nTarget == 0xFFFFFFFF )
		return false;

	m_nVerifyHash	= nHash;
	m_nVerifyBlock	= nTarget;
	m_nVerifyOffset	= nTarget * nBlockSize;
	m_nVerifyLength	= std::min( nBlockSize, m_nSize - m_nVerifyOffset );

	if ( m_nVerifyHash == HASH_TIGERTREE )
		m_pTigerTree.BeginBlockTest();
	else if ( m_nVerifyHash == HASH_ED2K )
		m_pHashset.BeginBlockTest();
	else if ( m_nVerifyHash == HASH_TORRENT )
		m_pTorrent.BeginBlockTest();

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTiger validation process

void CDownloadWithTiger::ContinueValidation()
{
	assert( m_nVerifyHash > HASH_NULL );
	assert( m_nVerifyBlock < 0xFFFFFFFF );

	std::vector< uint8_t > pChunk( 256 * 1024ull );

	for ( int32_t nRound = IsComplete() ? 10 : 2 ; nRound > 0 && m_nVerifyLength > 0 ; nRound-- )
	{
		uint64_t nChunk = std::min< uint64_t >( m_nVerifyLength, 256 * 1024ull );

		if ( ! ReadFile( m_nVerifyOffset, pChunk.data(), nChunk ) )
			break;

		if ( m_nVerifyHash == HASH_TIGERTREE )
			m_pTigerTree.AddToTest( pChunk.data(), (uint32_t)nChunk );
		else if ( m_nVerifyHash == HASH_ED2K )
			m_pHashset.AddToTest( pChunk.data(), (uint32_t)nChunk );
		else if ( m_nVerifyHash == HASH_TORRENT )
			m_pTorrent.AddToTest( pChunk.data(), (uint32_t)nChunk );
		else
			assert( false );

		m_nVerifyOffset += nChunk;
		m_nVerifyLength -= nChunk;
	}

	if ( m_nVerifyLength == 0 )
		FinishValidation();
}

void CDownloadWithTiger::FindZerosRangesHashset()
{

	if ( IsHashsetSet() )
	{
		uint64_t nOffset = 0;
		uint64_t nLength = 0;

		for ( uint32_t i = 0; i < m_nHashsetBlock; i++ )
		{
			if ( !m_pHashsetBlock[i] && m_pHashset.IsZeroBlock( i ) )
			{
				if ( nLength == 0 )
					nOffset = ED2K_PART_SIZE * i;
				
				nLength +=  ED2K_PART_SIZE;
			}
			else
			{
				if ( nLength > 0 )
					SubmitData( nOffset, nullptr, std::min( nLength, ( m_nSize - nOffset ) ) );

				nLength = 0;
			}
		}

		if ( nLength > 0 )
			SubmitData( nOffset, nullptr, std::min( nLength, ( m_nSize - nOffset ) ) );

		SetModified();
	}
}

void CDownloadWithTiger::FindZerosRangesTreeTiger()
{

	if ( IsTigerSet() )
	{
		uint32_t nBlockLength = m_pTigerTree.GetBlockLength();
		uint32_t nBlockCount = m_pTigerTree.GetBlockCount();

		uint64_t nOffset = 0;
		uint64_t nLength = 0;

		for ( uint32_t i = 0; i < nBlockCount; i++ )
		{
			if ( !m_pTigerBlock[i] && m_pTigerTree.IsZeroBlock( i ) )
			{
				if ( nLength == 0 )
					nOffset = nBlockLength * i;

				nLength += nBlockLength;
			}
			else
			{
				if ( nLength > 0 )
					SubmitData( nOffset, nullptr, std::min( nLength, ( m_nSize - nOffset ) ) );

				nLength = 0;
			}
		}

		if ( nLength > 0 )
			SubmitData( nOffset, nullptr, std::min( nLength, ( m_nSize - nOffset ) ) );

		SetModified();
	}
}

void CDownloadWithTiger::FinishValidation()
{
	Fragments::List oCorrupted( m_nSize );

	if ( m_nVerifyHash == HASH_TIGERTREE && IsTigerSet() )
	{
		if ( m_pTigerTree.FinishBlockTest( m_nVerifyBlock ) )
		{
			m_pTigerBlock[ m_nVerifyBlock ] = TRI_TRUE;
			m_nTigerSuccess ++;
		}
		else
		{
			m_pTigerBlock[ m_nVerifyBlock ] = TRI_FALSE;

			uint64_t nOffset = uint64_t(m_nVerifyBlock) * uint64_t(m_nTigerSize);
			oCorrupted.insert( oCorrupted.end(), Fragments::Fragment( nOffset,
				std::min( nOffset + m_nTigerSize, m_nSize ) ) );
		}
	}
	else if ( m_nVerifyHash == HASH_ED2K && IsHashsetSet() )
	{
		if ( m_pHashset.FinishBlockTest( m_nVerifyBlock ) )
		{
			m_pHashsetBlock[ m_nVerifyBlock ] = TRI_TRUE;
			m_nHashsetSuccess ++;
		}
		else
		{
			m_pHashsetBlock[ m_nVerifyBlock ] = TRI_FALSE;

			uint64_t nOffset = uint64_t(m_nVerifyBlock) * uint64_t(ED2K_PART_SIZE);
			oCorrupted.insert( oCorrupted.end(), Fragments::Fragment( nOffset,
				std::min( nOffset + ED2K_PART_SIZE, m_nSize ) ) );
		}
	}
	else if ( m_nVerifyHash == HASH_TORRENT && IsTorrentSet() )
	{
		if ( m_pTorrent.FinishBlockTest( m_nVerifyBlock ) )
		{
			m_pTorrentBlock[ m_nVerifyBlock ] = TRI_TRUE;
			m_nTorrentSuccess ++;

			OnFinishedTorrentBlock( m_nVerifyBlock );
		}
		else
		{
			m_pTorrentBlock[ m_nVerifyBlock ] = TRI_FALSE;

			uint64_t nOffset = uint64_t(m_nVerifyBlock) * uint64_t(m_nTorrentSize);
			oCorrupted.insert( oCorrupted.end(), Fragments::Fragment( nOffset,
				std::min( nOffset + m_nTorrentSize, m_nSize ) ) );
		}
	}

	if ( !oCorrupted.empty() && IsFileOpen() )
	{
		if ( IsTigerSet() )
			SubtractHelper( oCorrupted, m_pTigerBlock, m_nTigerBlock, m_nTigerSize );
		if ( IsHashsetSet() )
			SubtractHelper( oCorrupted, m_pHashsetBlock, m_nHashsetBlock, ED2K_PART_SIZE );
		if ( IsTorrentSet() )
			SubtractHelper( oCorrupted, m_pTorrentBlock, m_nTorrentBlock, m_nTorrentSize );

		Fragments::List::const_iterator pItr = oCorrupted.begin();
		const Fragments::List::const_iterator pEnd = oCorrupted.end();
		for ( ; pItr != pEnd ; ++pItr )
		{
			InvalidateFileRange( pItr->begin(), pItr->size() );
			RemoveOverlappingSources( pItr->begin(), pItr->size() );
		}

	}
	m_nVerifyHash	= HASH_NULL;
	m_nVerifyBlock	= 0xFFFFFFFF;
	m_nVerifyCookie++;

	SetModified();
}

void CDownloadWithTiger::SubtractHelper(Fragments::List& ppCorrupted, uint8_t* pBlock, uint64_t nBlock, uint64_t nSize)
{
	uint64_t nOffset = 0;

	while ( nBlock-- && !ppCorrupted.empty() )
	{
		if ( *pBlock++ == TRI_TRUE )
		{
			ppCorrupted.erase( Fragments::Fragment( nOffset, std::min( nOffset + nSize, m_nSize ) ) );
		}

		nOffset += nSize;
	}
}

Fragments::List CDownloadWithTiger::GetHashableFragmentList() const
{
	const Fragments::List oList = GetFullFragmentList();

	if ( ! oList.missing() )
		return oList;

	// Select hash with smallest parts
	int32_t nHash = HASH_NULL;
	uint32_t nSmallest = 0xffffffff;
	if ( IsTorrentSet() )
	{
		nHash = HASH_TORRENT;
		nSmallest = m_nTorrentSize;
	}
	if ( IsTigerSet() && Settings.Downloads.VerifyTiger &&
		 nSmallest > m_nTigerSize )
	{
		nHash = HASH_TIGERTREE;
		nSmallest = m_nTigerSize;
	}
	if ( IsHashsetSet() && Settings.Downloads.VerifyED2K &&
		 nSmallest > ED2K_PART_SIZE )
	{
		nHash = HASH_ED2K;
		nSmallest = ED2K_PART_SIZE;
	}

	if ( nHash == HASH_NULL )
		// No verify
		return oList;

	Fragments::List oResultList = oList;
	Fragments::List::const_iterator pItr = oList.begin();
	const Fragments::List::const_iterator pEnd = oList.end();
	for ( ; pItr != pEnd ; ++pItr )
	{
		uint64_t nStart = ( pItr->begin() / nSmallest ) * nSmallest;
		uint64_t nEnd   = std::min< uint64_t >( ( ( pItr->end() - 1ull ) / nSmallest + 1ull ) * nSmallest, m_nSize );
		oResultList.insert( Fragments::Fragment( nStart, nEnd ) );
	}

	return oResultList;
}

Fragments::List CDownloadWithTiger::GetWantedFragmentList() const
{
	std::unique_lock< decltype(m_pTigerSection) > oLock( m_pTigerSection, std::defer_lock );
	if ( ! oLock.try_lock_for( std::chrono::milliseconds(100) ) )
		return Fragments::List( 0 );

	const uint64_t nNow = GetVolumeComplete();
	if ( nNow != m_nWFLCookie || nNow == 0 )
	{
		m_nWFLCookie = nNow;
		const Fragments::List oList = inverse( GetHashableFragmentList() );
		m_oWFLCache = GetEmptyFragmentList();
		m_oWFLCache.erase( oList.begin(), oList.end() );
	}

	return m_oWFLCache;
}

bool CDownloadWithTiger::AreRangesUseful(const Fragments::List& oAvailable) const
{
	return IsValid() && GetWantedFragmentList().overlaps( oAvailable );
}

bool CDownloadWithTiger::IsRangeUseful(uint64_t nOffset, uint64_t nLength) const
{
	return IsValid() && GetWantedFragmentList().overlaps(
		Fragments::Fragment( nOffset, nOffset + nLength ) );
}

bool CDownloadWithTiger::IsRangeUsefulEnough(CDownloadTransfer* pTransfer, uint64_t nOffset, uint64_t nLength) const
{
	if ( ! IsValid() )
		return false;

	// range is useful if at least byte within the next amount of
	// data transferable within the next 5 seconds is useful
	uint32_t nLength2 = 5 * pTransfer->GetAverageSpeed();
	if ( nLength2 < nLength )
	{
		if ( ! pTransfer->m_bRecvBackwards )
			nOffset += nLength - nLength2;
		nLength = nLength2;
	}
	return GetWantedFragmentList().overlaps(
		Fragments::Fragment( nOffset, nOffset + nLength ) );
}

Fragments::List CDownloadWithTiger::GetPossibleFragments(const Fragments::List& oAvailable, Fragments::Fragment& oLargest)
{
	Fragments::List oPossible( oAvailable );

	if ( oAvailable.empty() )
	{
		oPossible = GetWantedFragmentList();
	}
	else
	{
		Fragments::List tmp = inverse( GetWantedFragmentList() );
		oPossible.erase( tmp.begin(), tmp.end() );
	}

	if ( oPossible.empty() )
		return oPossible;

	oLargest = *oPossible.largest_range();

	for ( const CDownloadTransfer* pTransfer = GetFirstTransfer(); ! oPossible.empty() && pTransfer; pTransfer = pTransfer->m_pDlNext )
	{
		pTransfer->SubtractRequested( oPossible );
	}

	return oPossible;
}

bool CDownloadWithTiger::GetFragment(CDownloadTransfer* pTransfer)
{
	if ( ! static_cast< CDownload* >( this ) ->PrepareFile() )
		return false;

	Fragments::Fragment oLargest( SIZE_UNKNOWN, SIZE_UNKNOWN );

	Fragments::List oAvailable = pTransfer->GetSource()->m_oAvailable;
	Fragments::List oPossible = GetPossibleFragments( oAvailable, oLargest );

	if ( oLargest.begin() == SIZE_UNKNOWN )
	{
		assert( oPossible.empty() );
		return false;
	}

	if ( ! oPossible.empty() )
	{
		CDownload* pDownload = static_cast< CDownload* >( this );

		Fragments::List::const_iterator pRange = oPossible.begin();
		Fragments::List::const_reverse_iterator pLastRange = oPossible.rbegin();

		uint64_t nChunkSize = (uint64_t) Settings.Downloads.ChunkSize;

		if ( pDownload->m_nBitrate > 8 && pDownload->m_nBitrate < (uint64_t) -1 )
			nChunkSize = std::max( pDownload->m_nBitrate / 8, nChunkSize );

		if ( pDownload->GetSize() > nChunkSize )
		{
			// Download firts and last chunk

			uint64_t nEndSize = pDownload->GetSize() - pLastRange->end();
			if ( pRange->begin() > nEndSize	&& nEndSize < nChunkSize )
			{
				pTransfer->m_bWantBackwards	= true;
				pTransfer->m_nLength = std::min( pLastRange->size(), nChunkSize - nEndSize );
				pTransfer->m_nOffset = std::max( pLastRange->begin(), pDownload->GetSize() - nChunkSize );

				return true;
			}
			else if ( pRange->begin() < nChunkSize )
			{
				pTransfer->m_bWantBackwards	= false;
				pTransfer->m_nOffset = pRange->begin();
				pTransfer->m_nLength = std::min( nChunkSize, pRange->end() ) - pTransfer->m_nOffset;

				return true;
			}
		}

		if ( nChunkSize
			&& pDownload->GetSize() > nChunkSize * 2 )
		{
			uint64_t nNewSpeed	= pTransfer->GetAverageSpeed();

			if ( nNewSpeed )
			{
				// Try download incomlete first and last chink

				Fragments::List oWantedAndAvailable( oAvailable );
				
				if ( oAvailable.empty() )
				{
					oWantedAndAvailable = GetWantedFragmentList();
				}
				else
				{
					Fragments::List tmp = inverse( GetWantedFragmentList() );
					oWantedAndAvailable.erase( tmp.begin(), tmp.end() );
				}

				bool bTransferFound = false;

				if ( ( ! oWantedAndAvailable.empty() ) 
					 && oWantedAndAvailable.begin()->begin() < nChunkSize  )
				{

					uint64_t nOffset = oWantedAndAvailable.begin()->begin();
					uint64_t nLength = 0;
					
					for ( CDownloadTransfer* pOther = GetFirstTransfer() ; pOther ; pOther = pOther->m_pDlNext )
					{
						if ( pTransfer != pOther && pOther->m_nPosition <= nChunkSize )
						{
							if ( pOther->m_bWantBackwards )
							{
								bTransferFound = true;
								break;
							}
							else if( pOther->m_nPosition == nOffset )
							{
								uint64_t nOldSpeed	= pOther->GetAverageSpeed();
								if ( nNewSpeed > nOldSpeed )
								{
									nLength = std::min( oWantedAndAvailable.begin()->end(),  nChunkSize ) - nOffset;
									if ( nOldSpeed > 0 )
										nLength = ( nLength * nNewSpeed ) / ( nNewSpeed + nOldSpeed );
									if ( nLength > 8 * 1024 )
										nLength /= 2;
								}
								else
									break;
							}
						}
					}
					if ( ! bTransferFound && nLength > 0 ){
						pTransfer->m_nOffset = nOffset;
						pTransfer->m_nLength = nLength;
						pTransfer->m_bWantBackwards	= true;
						return true;
					}
				}
				
				bTransferFound = false;
				
				uint64_t nLastChunk = pDownload->GetSize() - nChunkSize;
				
				if ( ( ! oWantedAndAvailable.empty() )
					&&  oWantedAndAvailable.rbegin()->end() > nLastChunk )
				{
					uint64_t nOffset = std::max( oWantedAndAvailable.rbegin()->begin() , nLastChunk );
					uint64_t nPosition = oWantedAndAvailable.rbegin()->end();
					uint64_t nLength = 0;
					
					for ( CDownloadTransfer* pOther = GetFirstTransfer() ; pOther ; pOther = pOther->m_pDlNext )
					{
						if ( pTransfer != pOther && pOther->m_nPosition >= nLastChunk  )
						{
							if ( ! pOther->m_bWantBackwards )
							{
								bTransferFound = true;
								break;
							}
							else if( pOther->m_nPosition == nPosition )
							{
								uint64_t nOldSpeed	= pOther->GetAverageSpeed();
								if ( nNewSpeed > nOldSpeed )
								{
									nLength = nPosition - nOffset;
									if ( nOldSpeed > 0 )
										nLength = ( nLength * nNewSpeed ) / ( nNewSpeed + nOldSpeed );
									if ( nLength > 8 * 1024 )
										nLength /= 2;
								}
								else
									break;
							}
						}
					}
					if ( ! bTransferFound && nLength > 0 ){
						pTransfer->m_nOffset = nOffset;
						pTransfer->m_nLength = nLength;
						pTransfer->m_bWantBackwards	= false;
						return true;
					}
				}
			}

			uint64_t nNonRandomEnd = pDownload->GetNonRandomEnd();

			if ( nNonRandomEnd )
			{
				Fragments::List::const_iterator pItr = oPossible.begin();
				const Fragments::List::const_iterator pEnd = oPossible.end();
			
				for ( ; pItr != pEnd ; ++pItr )
				{
					if ( pItr->begin() >= nNonRandomEnd )
						break;

					if ( pItr->end() > pDownload->m_nStartFrom )
					{
						pTransfer->m_nOffset = std::max( pItr->begin() , pDownload->m_nStartFrom );
						pTransfer->m_nLength = std::min( pItr->end() , nNonRandomEnd ) - pTransfer->m_nOffset;
						pTransfer->m_bWantBackwards	= false;
						return true;
					}
				}
			}
		}

		// Get random range to download
			
		pRange = oPossible.random_range();
		pTransfer->m_nOffset = pRange->begin();
		pTransfer->m_nLength = pRange->size();
		pTransfer->m_bWantBackwards	= false;

		return true;
	}
	else
	{
		CDownloadTransfer* pExisting = nullptr;
		CDownloadTransfer* pExistingBackwards = nullptr;
		CDownloadTransfer* pExistingTowards = nullptr;

		for ( CDownloadTransfer* pOther = GetFirstTransfer() ; pOther ; pOther = pOther->m_pDlNext )
		{
			if ( pOther->m_bRecvBackwards )
			{
				if ( pOther->m_nOffset + pOther->m_nLength - pOther->m_nPosition
					 != oLargest.end() ) continue;
			}
			else
			{
				if ( pOther->m_nOffset + pOther->m_nPosition != oLargest.begin() ) continue;
			}

			pExisting = pOther;

			if ( pOther->m_bRecvBackwards )
				pExistingBackwards = pOther;
			else
				pExistingTowards = pOther;
			
			if ( pExistingBackwards && pExistingTowards )
				break;
		}

		if ( pExisting == nullptr )
		{
			pTransfer->m_nOffset = oLargest.begin();
			pTransfer->m_nLength = oLargest.size();
			return true;
		}

		uint64_t nOldSpeed	= pExistingBackwards && pExistingTowards ? 
			pExistingBackwards->GetAverageSpeed() 
			:  pExisting->GetAverageSpeed();
		
		uint64_t nNewSpeed	= pExistingBackwards && pExistingTowards ? 
			pExistingTowards->GetAverageSpeed() 
			: pTransfer->GetAverageSpeed();

		uint64_t nLength	= oLargest.size() / 2;

		if ( nOldSpeed == 0 )
			nLength = oLargest.size();
		else if ( nNewSpeed )
			nLength = ( oLargest.size() * nNewSpeed ) / ( nNewSpeed + nOldSpeed );

		if ( nLength == 0 )
			nLength = 1;

		if ( pExistingBackwards && pExistingTowards )
		{ 
			pTransfer->m_nOffset		= oLargest.begin();
			pTransfer->m_nLength		= nLength;
			pTransfer->m_bWantBackwards	= true;
		}
		else if ( pExistingBackwards )
		{
			pTransfer->m_nOffset		= oLargest.begin();
			pTransfer->m_nLength		= nLength;
			pTransfer->m_bWantBackwards	= false;
		}
		else
		{
			pTransfer->m_nOffset		= oLargest.end() - nLength;
			pTransfer->m_nLength		= nLength;
			pTransfer->m_bWantBackwards	= true;
		}

		return true;
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTiger clear data

void CDownloadWithTiger::ResetVerification()
{
	std::lock_guard< decltype(m_pTigerSection) > oLock( m_pTigerSection );

	if ( m_nVerifyHash == HASH_TIGERTREE )
	{
		m_pTigerTree.FinishBlockTest( m_nVerifyBlock );
	}
	else if ( m_nVerifyHash == HASH_ED2K )
	{
		m_pHashset.FinishBlockTest( m_nVerifyBlock );
	}
	else if ( m_nVerifyHash == HASH_TORRENT )
	{
		m_pTorrent.FinishBlockTest( m_nVerifyBlock );
	}

	if ( m_pTigerBlock   ) std::memset( m_pTigerBlock, 0,    m_nTigerBlock );
	if ( m_pHashsetBlock ) std::memset( m_pHashsetBlock, 0,  m_nHashsetBlock );
	if ( m_pTorrentBlock ) std::memset( m_pTorrentBlock, 0,  m_nTorrentBlock );

	m_nTigerSuccess		= 0;
	m_nHashsetSuccess	= 0;
	m_nTorrentSuccess	= 0;

	m_nVerifyHash		= HASH_NULL;
	m_nVerifyBlock		= 0xFFFFFFFF;

	m_nVerifyCookie++;
	SetModified();
}

void CDownloadWithTiger::ClearVerification()
{
	std::lock_guard< decltype(m_pTigerSection) > oLock( m_pTigerSection );

	ResetVerification();

	if ( m_pTigerBlock   ) delete [] m_pTigerBlock;
	if ( m_pHashsetBlock ) delete [] m_pHashsetBlock;

	m_pTigerBlock		= nullptr;
	m_nTigerBlock		= 0;
	m_pHashsetBlock		= nullptr;
	m_nHashsetBlock		= 0;

	m_pTigerTree.Clear();
	m_pHashset.Clear();

	m_nVerifyCookie++;
	SetModified();
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithTiger serialize

//////////////////////////////////////////////////////////////////////
// CDownloadWithTiger XML persistence

void CDownloadWithTiger::ToXML(tinyxml2::XMLElement* pNode)
{
	CDownloadWithTorrent::ToXML( pNode );

	std::lock_guard< decltype(m_pTigerSection) > oLock( m_pTigerSection );

	tinyxml2::XMLElement* pHashes = (pNode)->InsertNewChildElement( "hashes" );

	// Tiger tree
	{
		tinyxml2::XMLElement* pTree = (pHashes)->InsertNewChildElement( "tigerTree" );
		(pTree)->SetAttribute( "height", (uint32_t)m_pTigerTree.GetHeight() );

		if ( uint32_t nSize = m_pTigerTree.GetSerialSize() )
		{
			std::vector< uint8_t > oData( nSize );
			m_pTigerTree.Save( &oData[0] );
			(pTree)->SetAttribute( "data", Conv::Base64Encode( &oData[0], nSize ).c_str() );
		}

		if ( m_pTigerTree.IsAvailable() )
		{
			(pTree)->SetAttribute( "block", (uint32_t)m_nTigerBlock );
			(pTree)->SetAttribute( "size", (uint32_t)m_nTigerSize );
			(pTree)->SetAttribute( "success", (uint32_t)m_nTigerSuccess );

			if ( m_pTigerBlock && m_nTigerBlock )
				(pTree)->SetAttribute( "blockState", Conv::Base64Encode( m_pTigerBlock, m_nTigerBlock ).c_str() );
		}
	}

	// ED2K hashset
	{
		tinyxml2::XMLElement* pSet = (pHashes)->InsertNewChildElement( "hashset" );
		(pSet)->SetAttribute( "count", (uint32_t)m_pHashset.GetSize() );

		if ( uint32_t nSize = m_pHashset.GetSerialSize() )
		{
			std::vector< uint8_t > oData( nSize );
			m_pHashset.Save( &oData[0] );
			(pSet)->SetAttribute( "data", Conv::Base64Encode( &oData[0], nSize ).c_str() );
		}

		if ( m_pHashset.IsAvailable() )
		{
			(pSet)->SetAttribute( "block", (uint32_t)m_nHashsetBlock );
			(pSet)->SetAttribute( "success", (uint32_t)m_nHashsetSuccess );

			if ( m_pHashsetBlock && m_nHashsetBlock )
				(pSet)->SetAttribute( "blockState", Conv::Base64Encode( m_pHashsetBlock, m_nHashsetBlock ).c_str() );
		}
	}
}

bool CDownloadWithTiger::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( ! CDownloadWithTorrent::FromXML( pNode ) )
		return false;

	std::lock_guard< decltype(m_pTigerSection) > oLock( m_pTigerSection );

	const tinyxml2::XMLElement* pHashes = (pNode)->FirstChildElement( "hashes" );
	if ( pHashes == nullptr )
		return true;

	const tinyxml2::XMLElement* pTree = (pHashes)->FirstChildElement( "tigerTree" );
	if ( pTree != nullptr )
	{
		m_pTigerTree.SetHeight( (uint32_t)(pTree)->UnsignedAttribute( "height" ) );

		if ( uint32_t nSize = m_pTigerTree.GetSerialSize() )
		{
			std::vector< uint8_t > oData;
			if ( ! Conv::Base64Decode( (pTree)->Attribute( "data" ), oData ) || oData.size() < nSize )
				return false;

			m_pTigerTree.Load( &oData[0] );
		}

		if ( m_pTigerTree.IsAvailable() )
		{
			m_pTigerTree.SetupParameters( m_nSize );

			m_nTigerBlock = (uint32_t)(pTree)->UnsignedAttribute( "block" );
			m_nTigerSize = (uint32_t)(pTree)->UnsignedAttribute( "size" );
			m_nTigerSuccess = (uint32_t)(pTree)->UnsignedAttribute( "success" );

			if ( m_nTigerBlock )
			{
				m_pTigerBlock = new uint8_t[ m_nTigerBlock ];

				std::vector< uint8_t > oState;
				if ( Conv::Base64Decode( (pTree)->Attribute( "blockState" ), oState ) && oState.size() >= m_nTigerBlock )
					memcpy( m_pTigerBlock, &oState[0], m_nTigerBlock );
				else
					memset( m_pTigerBlock, TRI_UNKNOWN, m_nTigerBlock );
			}
		}
	}

	const tinyxml2::XMLElement* pSet = (pHashes)->FirstChildElement( "hashset" );
	if ( pSet != nullptr )
	{
		m_pHashset.SetSize( (uint32_t)(pSet)->UnsignedAttribute( "count" ) );

		if ( uint32_t nSize = m_pHashset.GetSerialSize() )
		{
			std::vector< uint8_t > oData;
			if ( ! Conv::Base64Decode( (pSet)->Attribute( "data" ), oData ) || oData.size() < nSize )
				return false;

			m_pHashset.Load( &oData[0] );
		}

		if ( m_pHashset.IsAvailable() )
		{
			m_nHashsetBlock = (uint32_t)(pSet)->UnsignedAttribute( "block" );
			m_nHashsetSuccess = (uint32_t)(pSet)->UnsignedAttribute( "success" );

			if ( m_nHashsetBlock )
			{
				m_pHashsetBlock = new uint8_t[ m_nHashsetBlock ];

				std::vector< uint8_t > oState;
				if ( Conv::Base64Decode( (pSet)->Attribute( "blockState" ), oState ) && oState.size() >= m_nHashsetBlock )
					memcpy( m_pHashsetBlock, &oState[0], m_nHashsetBlock );
				else
					memset( m_pHashsetBlock, TRI_UNKNOWN, m_nHashsetBlock );
			}
		}
	}

	return true;
}
