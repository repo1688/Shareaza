#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "BTInfo.h"
#include "Download.h"
#include "FragmentedFile.h"
#include "Library.h"
#include "SharedFile.h"
#include "TransferFile.h"
#include <tinyxml2.h>
#include "ValueConv.h"

// Native (non-lambda) lookup for the first part greater than nOffset
CFragmentedFile::CVirtualFile::const_iterator CFragmentedFile::FindFirstGreater(
	const CVirtualFile& oFile, uint64_t nOffset)
{
	CFragmentedFile::Greater oGreater;
	for ( CFragmentedFile::CVirtualFile::const_iterator it = oFile.begin();
		it != oFile.end(); ++it )
		if ( oGreater( *it, nOffset ) ) return it;
	return oFile.end();
}

// Phase 1：去掉 IMPLEMENT_DYNCREATE(CFragmentedFile, CObject)

CFragmentedFile::CVirtualFilePart::CVirtualFilePart() :
	m_pFile( nullptr ),
	m_nOffset( 0 ),
	m_bWrite( false ),
	m_nPriority( CFragmentedFile::prNormal )
{
}

CFragmentedFile::CVirtualFilePart::CVirtualFilePart(const CVirtualFilePart& pFile) :
	CShareazaFile( pFile ),
	m_pFile( pFile.m_pFile ),
	m_nOffset( pFile.m_nOffset ),
	m_bWrite( pFile.m_bWrite ),
	m_nPriority( pFile.m_nPriority )
{
}

CFragmentedFile::CVirtualFilePart& CFragmentedFile::CVirtualFilePart::operator=(const CVirtualFilePart& pFile)
{
	CShareazaFile::Assign( pFile );
	m_pFile = pFile.m_pFile;
	m_nOffset = pFile.m_nOffset;
	m_bWrite = pFile.m_bWrite;
	m_nPriority = pFile.m_nPriority;
	return *this;
}

void CFragmentedFile::CVirtualFilePart::Release()
{
	if ( m_pFile )
	{
		m_pFile->Release();
		m_pFile = nullptr;
	}
}

//////////////////////////////////////////////////////////////////////
// CFragmentedFile construction

CFragmentedFile::CFragmentedFile() :
	m_nUnflushed	( 0 )
,	m_oFList		( 0 )
,	m_nFileError	( 0 )
,	m_dwRef			( 1 )
,	m_pDownload		( nullptr )
{
}

void CFragmentedFile::SetDownload(const CDownload* pDownload)
{
	m_pDownload = pDownload;
}

CFragmentedFile::~CFragmentedFile()
{
	assert( m_dwRef == 0 );

	Close();
}

uint32_t CFragmentedFile::AddRef()
{
	return (uint32_t)( m_dwRef.fetch_add( 1, std::memory_order_relaxed ) + 1 );
}

uint32_t CFragmentedFile::Release()
{
	if ( m_dwRef.load( std::memory_order_relaxed ) == 0 )
		return 0;

	uint32_t ref_count = (uint32_t)( m_dwRef.fetch_sub( 1, std::memory_order_acq_rel ) - 1 );
	if ( ref_count )
		return ref_count;
	delete this;
	return 0;
}

// Phase 1：删掉 _DEBUG 下的 AssertValid() + Dump() override（CObject 基类已移除）
// 原：#ifdef _DEBUG 块包含 AssertValid/Dump 两个虚函数，都调 CObject::AssertValid()/Dump()
//
// 可独立保留 Validate m_oFile 连续性的检查逻辑（非虚函数），以后有需要再加

//////////////////////////////////////////////////////////////////////
// CFragmentedFile open

bool CFragmentedFile::Open(const wchar_t* pszFile, uint64_t nOffset, uint64_t nLength, bool bWrite, const wchar_t* pszName, int32_t nPriority)
{
	if ( ! pszFile || ! *pszFile )
	{
		// Bad file name
		m_nFileError = ENOENT;
		return false;
	}

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	m_nFileError = 0;

	CVirtualFile::iterator pItr = m_oFile.end();
	for ( CVirtualFile::iterator i = m_oFile.begin(); i != m_oFile.end(); ++i )
	{
		if ( i->Equals( pszFile ) ) { pItr = i; break; }
	}
	bool bNew = ( pItr == m_oFile.end() );
	if ( bNew )
	{
		// Use new
		CVirtualFilePart part;
		part.m_sPath = pszFile;
		part.m_nOffset = nOffset;
		part.m_bWrite = bWrite;
		part.m_nPriority = nPriority;

		if ( pszName )
			part.m_sName = SafeFilename( pszName, true );

		m_oFile.push_back( part );
		pItr = --m_oFile.end();
	}
	else
	{
		// Use existing
		if ( (*pItr).m_pFile )
			// Already opened
			return ! bWrite || (*pItr).m_pFile->EnsureWrite();
	}

	// Guess existing path
	std::wstring& strPath = (*pItr).m_sPath;
	if ( ! RazaPathFileExists(  ( strPath ).c_str()  ) )
	{
		const std::wstring strFileName = RazaPathFindFileName( strPath.c_str() );
		const std::wstring strIncompletePath = Settings.Downloads.IncompletePath + L"\\" + strFileName;
		if ( RazaPathFileExists(  ( strIncompletePath ).c_str()  ) )
		{
			strPath = strIncompletePath;
		}
		else
		{
			if ( m_pDownload )
			{
				const size_t nSep = RazaFindPathSep( m_pDownload->m_sPath );
			const std::wstring strSDPath = ( nSep == std::wstring::npos ? std::wstring() : m_pDownload->m_sPath.substr( 0,  nSep + 1  ) ) + strFileName;
				if ( RazaPathFileExists(  ( strSDPath ).c_str()  ) )
				{
					strPath = strSDPath;
				}
			}
		}
	}

	uint64_t nRealLength = SIZE_UNKNOWN;
	CTransferFile* pFile = TransferFiles.Open( strPath.c_str(), bWrite );
	if ( pFile )
	{
		m_nFileError = 0;
		nRealLength = pFile->GetSize();
		if ( pFile->IsExists() && nLength == SIZE_UNKNOWN )
		{
			nLength = nRealLength;
		}
		else if ( ! pFile->IsWritable() && nRealLength != nLength )
		{
			// Wrong file
			pFile->Release();
			pFile = nullptr;
			m_nFileError = EIO;
		}
	}
	else
	{
		// File error
		m_nFileError = static_cast< uint32_t >( errno );
	}
	(*pItr).m_nSize = nLength;
	(*pItr).m_pFile = pFile;

	std::sort( m_oFile.begin(), m_oFile.end(), Less() );

	// Set minimum size
	uint64_t nLastBlockLength = m_oFile.back().m_nSize;
	m_oFList.ensure( ( nLastBlockLength == SIZE_UNKNOWN ) ? SIZE_UNKNOWN :
		( m_oFile.back().m_nOffset + nLastBlockLength ) );

	if ( ! pFile || ! pFile->IsExists() || ( m_oFList.empty() && nRealLength != nLength ) )
		// Add empty fragment for new file
		m_oFList.insert( Fragments::Fragment( nOffset, nOffset + nLength ) );
	else if ( pFile && pFile->IsExists() && ! bWrite && ! m_oFList.empty() )
		// Remove empty fragment (if any) for complete file
		m_oFList.erase( Fragments::Fragment( nOffset, nOffset + nRealLength ) );

	assert( (this) != nullptr );

	return pFile && ( m_nFileError == 0 );
}

bool CFragmentedFile::Open(const CShareazaFile* pSHFile, bool bWrite)
{
	m_sFileError.clear();

	std::wstring strSource;
	if ( ! m_oFile.empty() )
	{
		// Reopen file
		strSource = m_oFile.front().m_sPath;
	}
	else if ( bWrite )
	{
		// Generate new filename (inside incomplete folder)
		strSource = std::format( L"{}\\{}.partial", 
			Settings.Downloads.IncompletePath.c_str(),  pSHFile->GetFilename().c_str()  );
	}
	else if ( RazaPathFileExists(  ( pSHFile->m_sPath ).c_str()  ) )
	{
		// Use specified file path
		strSource = pSHFile->m_sPath;
	}
	else
	{
		// Open existing file from library
		std::unique_lock< decltype(Library.m_pSection) > oLock( Library.m_pSection );
		if ( CLibraryFile* pFile = LibraryMaps.LookupFileByHash( pSHFile, false, true ) )
		{
			strSource = pFile->GetPath();
		}
	}

	if ( ! Open( strSource.c_str(), 0, pSHFile->m_nSize, bWrite, pSHFile->m_sName.c_str() ) )
	{
		m_sFileError = bWrite ? std::format( L"Unable to create local file \"{}\" for download, aborting.", strSource.c_str() ) : std::format( L"Unable to open local file \"{}\" for download, aborting.", strSource.c_str() );

		Close();
		return false;
	}

	return true;
}

bool CFragmentedFile::Open(const CBTInfo& oInfo, bool bWrite)
{
	m_sFileError.clear();

	size_t i = 0;
	const size_t nCount = m_oFile.size();
	uint64_t nOffset = 0;

	if ( bWrite && nCount == 0 && oInfo.GetCount() == 0 && oInfo.m_nSize != SIZE_UNKNOWN )
	{
		std::wstring strSource;
		// Generate new filename (inside incomplete folder)
		strSource = std::format( L"{}\\{}.partial", 
			Settings.Downloads.IncompletePath.c_str(),  oInfo.GetFilename().c_str() );
		
		if ( ! Open( strSource.c_str(), nOffset, oInfo.m_nSize, bWrite, oInfo.m_sName.c_str() ) )
		{
			m_sFileError = bWrite ? std::format( L"Unable to create local file \"{}\" for download, aborting.", strSource.c_str() ) : std::format( L"This torrent includes the file \"{}\", but Shareaza cannot find this file in your library. If possible, move the file to a shared folder and try again.", strSource.c_str() );

			Close();
			return false;
		}

		nOffset += oInfo.m_nSize;
	}

	for ( CBTInfo::CBTFile* pBTFile : oInfo.m_pFiles )
	{
		assert( pBTFile->m_nSize != SIZE_UNKNOWN );

		std::wstring strSource;
		if ( i < nCount )
		{
			// Reopen file
			strSource = m_oFile[ i ].m_sPath;
		}
		else if ( bWrite )
		{
			// Generate new filename (inside incomplete folder)
			strSource = std::format( L"{}\\{}_{}.partial", 
				Settings.Downloads.IncompletePath.c_str(),  oInfo.GetFilename().c_str(),  (uint32_t)i  );
		}
		else
		{
			// Open existing file from library
			strSource = pBTFile->FindFile();
		}

		if ( ! Open( strSource.c_str(), nOffset, pBTFile->m_nSize, bWrite, pBTFile->m_sPath.c_str() ) )
		{
			m_sFileError = bWrite ? std::format( L"Unable to create local file \"{}\" for download, aborting.", strSource.c_str() ) : std::format( L"This torrent includes the file \"{}\", but Shareaza cannot find this file in your library. If possible, move the file to a shared folder and try again.", strSource.c_str() );

			Close();
			return false;
		}

		// Refill missed hashes
		std::lock_guard< decltype(Library.m_pSection) > oLock( Library.m_pSection );
		if ( const CLibraryFile* pLibraryFile = LibraryMaps.LookupFileByPath( strSource.c_str() ) )
		{
			if ( ! pBTFile->m_oSHA1 && pLibraryFile->m_oSHA1 )
				pBTFile->m_oSHA1 = pLibraryFile->m_oSHA1;
			if ( ! pBTFile->m_oTiger && pLibraryFile->m_oTiger )
				pBTFile->m_oTiger = pLibraryFile->m_oTiger;
			if ( ! pBTFile->m_oED2K && pLibraryFile->m_oED2K )
				pBTFile->m_oED2K = pLibraryFile->m_oED2K;
			if ( ! pBTFile->m_oMD5 && pLibraryFile->m_oMD5 )
				pBTFile->m_oMD5 = pLibraryFile->m_oMD5;
		}

		nOffset += pBTFile->m_nSize;
		++i;
	}

	return true;
}

bool CFragmentedFile::FindByPath(const std::wstring& sPath) const
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	for ( CVirtualFile::const_iterator i = m_oFile.begin(); i != m_oFile.end(); ++i )
		if ( ! RazaStrICmp( (*i).m_sPath.c_str(), sPath.c_str() ) )
			// Our subfile
			return true;

	return false;
}

bool CFragmentedFile::IsOpen() const
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	if ( m_oFile.empty() )
		// No subfiles
		return false;

	for ( CVirtualFile::const_iterator i = m_oFile.begin(); i != m_oFile.end(); ++i )
		if ( ! (*i).m_pFile || ! (*i).m_pFile->IsOpen() )
			// Closed subfile
			return false;

	return true;
}

uint64_t CFragmentedFile::GetOffset(uint32_t nIndex) const
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	return ( nIndex < m_oFile.size() ) ? m_oFile[ nIndex ].m_nOffset : 0;
}

uint64_t CFragmentedFile::GetLength(uint32_t nIndex) const
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	return ( nIndex < m_oFile.size() ) ? m_oFile[ nIndex ].m_nSize : SIZE_UNKNOWN;
}

std::wstring CFragmentedFile::GetPath(uint32_t nIndex) const
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	return ( nIndex < m_oFile.size() ) ? m_oFile[ nIndex ].m_sPath : std::wstring();
}

void CFragmentedFile::SetPath(uint32_t nIndex, const wchar_t* szPath)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	if ( nIndex < m_oFile.size() )
		m_oFile[ nIndex ].m_sPath = szPath;
}

std::wstring CFragmentedFile::GetName(uint32_t nIndex) const
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	return ( nIndex < m_oFile.size() ) ? m_oFile[ nIndex ].m_sName : std::wstring();
}

void CFragmentedFile::SetName(uint32_t nIndex, const wchar_t* szName)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	if ( nIndex < m_oFile.size() )
		m_oFile[ nIndex ].m_sName = SafeFilename( szName, true );
}

int32_t CFragmentedFile::GetPriority(uint32_t nIndex) const
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	return ( nIndex < m_oFile.size() ) ? m_oFile[ nIndex ].m_nPriority : prNotWanted;
}

void CFragmentedFile::SetPriority(uint32_t nIndex, int32_t nPriority)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	if ( nIndex < m_oFile.size() )
		m_oFile[ nIndex ].m_nPriority = nPriority;
}

float CFragmentedFile::GetProgress(uint32_t nIndex) const
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	if ( nIndex >= m_oFile.size() )
		return -1.f;
	else if ( m_oFile[ nIndex ].m_nSize == 0 )
		return 100.f;
	else
		return ( (float)GetCompleted( m_oFile[ nIndex ].m_nOffset,
			m_oFile[ nIndex ].m_nSize ) * 100.f ) / (float)m_oFile[ nIndex ].m_nSize;
}

Fragments::List CFragmentedFile::GetFullFragmentList() const
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	Fragments::List oList( m_oFList.limit() );
	CVirtualFile::const_iterator pItr = m_oFile.begin();
	const CVirtualFile::const_iterator pEnd = m_oFile.end();
	for ( ; pItr != pEnd ; ++pItr )
	{
		if ( (*pItr).m_nPriority != prNotWanted )
			oList.insert( Fragments::Fragment( (*pItr).m_nOffset, (*pItr).m_nOffset + (*pItr).m_nSize ) );
	}

	return oList;
}

Fragments::List CFragmentedFile::GetWantedFragmentList() const
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	// TODO: Implement several priorities
	// TODO: Optimize this by caching

	// Exclude not wanted files
	Fragments::List oList( m_oFList );
	for ( CVirtualFile::const_iterator i = m_oFile.begin(); i != m_oFile.end(); ++i )
		if ( (*i).m_nPriority == prNotWanted )
			oList.erase( Fragments::Fragment( (*i).m_nOffset, (*i).m_nOffset + (*i).m_nSize ) );

	return oList;
}

uint64_t CFragmentedFile::GetCompleted(uint64_t nOffset, uint64_t nLength) const
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	// TODO: Optimize this
	Fragments::List oList( m_oFList );
	oList.insert( Fragments::Fragment( 0, nOffset ) );
	oList.insert( Fragments::Fragment( nOffset + nLength, m_oFList.limit() ) );

	return oList.missing();
}

uint64_t CFragmentedFile::GetCompleted(uint32_t nIndex) const
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	return ( nIndex < m_oFile.size() ) ?
		GetCompleted( m_oFile[ nIndex ].m_nOffset, m_oFile[ nIndex ].m_nSize ) : 0;
}

int32_t CFragmentedFile::SelectFile(std::unique_lock< std::recursive_timed_mutex >* pLock) const
{
	int32_t nCount = GetCount();
	if ( nCount == 1 )
	{
		// Single file download
		return 0;
	}
	else if ( nCount > 1 )
	{
		std::vector< std::wstring > pNames;
		std::vector< int32_t> pIndexes;

		{
			std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
			int32_t index = 0;
			for( CVirtualFile::const_iterator i = m_oFile.begin(); i != m_oFile.end(); ++i, ++index )
				if ( GetCompleted( (*i).m_nOffset, (*i).m_nSize ) > 0 )
				{
					pNames.push_back( (*i).m_sName );
					pIndexes.push_back( index );
				}
		}

		if ( pLock ) pLock->unlock();

		int32_t nResult = -1;

		if ( pLock ) pLock->lock();

		return nResult;
	}
	else
	{
		// File closed
		return -1;
	}
}

//////////////////////////////////////////////////////////////////////
// CFragmentedFile delete

void CFragmentedFile::Delete()
{
	CVirtualFile oFoo;

	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		// Enumerate all subfiles
		CVirtualFile::const_iterator pItr = m_oFile.begin();
		const CVirtualFile::const_iterator pEnd = m_oFile.end();
		for ( ; pItr != pEnd; ++pItr )
			oFoo.push_back( *pItr );

		// Close own handles
		std::for_each( m_oFile.begin(), m_oFile.end(), Releaser() );

		m_oFile.clear();

		m_nUnflushed = 0;
	}

	CVirtualFile::const_iterator pItr = oFoo.begin();
	const CVirtualFile::const_iterator pEnd = oFoo.end();
	for( ; pItr != pEnd; ++pItr )
	{
		// Delete subfile
		bool bToRecycleBin = !(*pItr).m_bWrite;
		DeleteFileEx( (*pItr).m_sPath.c_str(), true, bToRecycleBin, true );
	}
}

uint32_t CFragmentedFile::Move(uint32_t nIndex, const wchar_t* pszDestination, RazaProgressRoutine lpProgressRoutine, CDownloadTask* pTask)
{
	std::wstring sPath, sName;
	bool bSkip;

	// Get subfile attributes
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		if ( nIndex >= m_oFile.size() )
			return ENOENT;

		sPath = m_oFile[ nIndex ].m_sPath;
		sName = m_oFile[ nIndex ].m_sName;
		bSkip = ( m_oFile[ nIndex ].m_nPriority == prNotWanted );

		// Close our handle
		m_oFile[ nIndex ].Release();

		// Make read-only
		m_oFile[ nIndex ].m_bWrite = false;
	}

	assert( ! sName.empty() );

	std::wstring strTarget = RazaJoinPath( RazaNormalizePath( pszDestination ? pszDestination : L"" ), RazaNormalizePath( sName ) );
	const size_t nTargetSep = RazaFindPathSep( strTarget );
	std::wstring strTargetDir = strTarget.substr( 0,  nTargetSep == std::wstring::npos ? 0 : nTargetSep + 1  );
	const bool bIsFolder = ( ! sName.empty() && RazaIsPathSep( sName[ sName.length() - 1 ] ) );

	if ( ! RazaStrICmp( strTarget.c_str(), sPath.c_str() ) )
		// Already moved
		return 0;

	if ( bSkip )
		wprintf( L"Skipping \"%s\"...\n", sPath.c_str() );
	else
		wprintf( L"Moving \"%s\" to \"%s\"...\n", sPath.c_str(), strTargetDir.c_str() );

	// Close chained uploads
	theApp.OnRename( sPath.c_str() );

	// Create directory for file recursively
	const size_t nDirSep = RazaFindPathSep( strTarget );
	bool bSuccess = CreateDirectory( ( nDirSep == std::wstring::npos ? L"." : strTarget.substr( 0,  nDirSep  ).c_str() ) );
	uint32_t dwError = static_cast< uint32_t >( errno );
	if ( bSuccess )
	{
		if ( bSkip || bIsFolder )
			bSuccess = DeleteFileEx( sPath.c_str(), false, true, true );
		else
		{
			const size_t nNameSep = RazaFindPathSep( sName );
			const size_t nDot = sName.rfind( L'.' );
			const bool bHasDot = ( nDot != std::wstring::npos && ( nNameSep == std::wstring::npos || nDot > nNameSep ) );
			const std::wstring strBase = RazaNormalizePath( pszDestination ? pszDestination : L"" );

			if (Settings.Downloads.RenameIfExists)
				for (int32_t index = 0; RazaPathFileExists(  strTarget.c_str()  ); index++ )
				{
					if ( bHasDot )
						strTarget = RazaJoinPath( strBase, std::format( L"{}_{}{}", sName.substr( 0,  nDot  ), index, sName.substr( nDot ) ) );
					else
						strTarget = RazaJoinPath( strBase, std::format( L"{}_{}", sName, index ) );
				}

			// Check if the target file exists
			// Try to get the file attributes
			uv_fs_t oStat = {};
			const bool bTargetExists = ( uv_fs_stat( nullptr, &oStat, RazaUtf16ToUtf8( strTarget.c_str() ).c_str(), nullptr ) == 0 );
			uv_fs_req_cleanup( &oStat );
			if ( bTargetExists )
			{
				// The file exists
				const size_t nLastSep = RazaFindPathSep( strTarget );
				const size_t nTargetDot = strTarget.rfind( L'.' );
				const bool bTargetHasDot = ( nTargetDot != std::wstring::npos && ( nLastSep == std::wstring::npos || nTargetDot > nLastSep ) );
				const std::wstring fileExtension = bTargetHasDot ? strTarget.substr( nTargetDot ) : std::wstring();
				const std::wstring fileName = bTargetHasDot ? strTarget.substr( 0, nTargetDot ) : strTarget;
				wchar_t szTimestamp[ 32 ] = {};
				const std::time_t tNowTime = std::time( nullptr );
				static std::mutex s_oLocalTimeLock;
				std::tm tLocalTime = {};
				{
					std::lock_guard< std::mutex > oLock( s_oLocalTimeLock );
					if ( const std::tm* pLocal = std::localtime( &tNowTime ) )
						tLocalTime = *pLocal;
				}
				wcsftime( szTimestamp, 32, L"%Y%m%d%H%M%S", &tLocalTime );
				std::wstring currentTimestamp = szTimestamp;
				std::wstring newFileName = fileName + L" (" + currentTimestamp + L")" + fileExtension;
				strTarget = newFileName;
			}

			// Move/copy file using uv_fs_rename with cross-volume chunked copy fallback.
			{
				const std::string sFrom = RazaUtf16ToUtf8( sPath.c_str() );
				const std::string sTo = RazaUtf16ToUtf8( strTarget.c_str() );
				uv_fs_t oReq = {};
				int nRes = uv_fs_rename( nullptr, &oReq, sFrom.c_str(), sTo.c_str(), nullptr );
				uv_fs_req_cleanup( &oReq );
				if ( nRes == 0 )
				{
					if ( lpProgressRoutine )
					{
						uv_fs_t oStatReq = {};
						const int nStat = uv_fs_stat( nullptr, &oStatReq, sTo.c_str(), nullptr );
						const uint64_t nTotal = nStat < 0 ? 0 : static_cast< uint64_t >( oStatReq.statbuf.st_size );
						uv_fs_req_cleanup( &oStatReq );
						lpProgressRoutine( nTotal, nTotal, pTask );
					}
					bSuccess = true;
				}
				else if ( nRes == -UV_EXDEV )
				{
					uv_fs_t oOpenReq = {};
					const uv_file hSrc = uv_fs_open( nullptr, &oOpenReq, sFrom.c_str(), UV_FS_O_RDONLY, 0, nullptr );
					uv_fs_req_cleanup( &oOpenReq );
					if ( hSrc >= 0 )
					{
						uv_fs_t oSizeReq = {};
						const int nStat = uv_fs_fstat( nullptr, &oSizeReq, hSrc, nullptr );
						const int64_t nTotal = nStat < 0 ? -1 : static_cast< int64_t >( oSizeReq.statbuf.st_size );
						uv_fs_req_cleanup( &oSizeReq );
						uv_fs_t oDstReq = {};
						const uv_file hDst = uv_fs_open( nullptr, &oDstReq, sTo.c_str(),
							UV_FS_O_WRONLY | UV_FS_O_CREAT | UV_FS_O_TRUNC, 0644, nullptr );
						uv_fs_req_cleanup( &oDstReq );
						if ( hDst >= 0 )
						{
							std::vector< uint8_t > oBuf( 1024 * 1024 );
							int64_t nCopied = 0;
							while ( nTotal < 0 || nCopied < nTotal )
							{
								const size_t nWant = nTotal < 0 ? oBuf.size()
									: static_cast< size_t >( std::min< int64_t >( oBuf.size(), nTotal - nCopied ) );
								uv_buf_t oChunk = uv_buf_init( reinterpret_cast< char* >( oBuf.data() ),
									static_cast< unsigned int >( nWant ) );
								uv_fs_t oReadReq = {};
								const int64_t nRead = uv_fs_read( nullptr, &oReadReq, hSrc, &oChunk, 1, nCopied, nullptr );
								uv_fs_req_cleanup( &oReadReq );
								if ( nRead <= 0 ) break;
								uv_buf_t oOut = uv_buf_init( reinterpret_cast< char* >( oBuf.data() ),
									static_cast< unsigned int >( nRead ) );
								uv_fs_t oWriteReq = {};
								const int64_t nWritten = uv_fs_write( nullptr, &oWriteReq, hDst, &oOut, 1, nCopied, nullptr );
								uv_fs_req_cleanup( &oWriteReq );
								if ( nWritten != nRead ) break;
								nCopied += nRead;
								if ( lpProgressRoutine )
									lpProgressRoutine( nTotal > 0 ? static_cast< uint64_t >( nTotal ) : 0,
										static_cast< uint64_t >( nCopied ), pTask );
							}
							uv_fs_t oCloseDst = {};
							uv_fs_close( nullptr, &oCloseDst, hDst, nullptr );
							uv_fs_req_cleanup( &oCloseDst );
							if ( nTotal < 0 || nCopied == nTotal )
							{
								uv_fs_t oUnlinkReq = {};
								const int nUnlink = uv_fs_unlink( nullptr, &oUnlinkReq, sFrom.c_str(), nullptr );
								uv_fs_req_cleanup( &oUnlinkReq );
								bSuccess = ( nUnlink == 0 );
							}
						}
						uv_fs_t oCloseSrc = {};
						uv_fs_close( nullptr, &oCloseSrc, hSrc, nullptr );
						uv_fs_req_cleanup( &oCloseSrc );
					}
				}
				else
				{
					errno = static_cast< int >( static_cast< uint32_t >( -nRes ) );
				}
			}
		}
		dwError = static_cast< uint32_t >( errno );
	}

	if ( ! bSuccess )
		wprintf( L"Moving \"%s\" failed with error: %s\n", sPath.c_str(), GetErrorString( dwError ).c_str() );

	// Set subfile new attributes
	if ( bSuccess )
		SetPath( nIndex, strTarget.c_str() );

	if ( ! bSkip )
		// ReEnable uploads
		theApp.OnRename( sPath.c_str(), bSuccess ? strTarget.c_str() : sPath.c_str() );

	Library.Update( true );

	return ( bSuccess ? 0 : dwError );
}

//////////////////////////////////////////////////////////////////////
// CFragmentedFile flush

bool CFragmentedFile::Flush()
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	if ( m_nUnflushed == 0 )
		// No unflushed data left
		return false;

	if ( m_oFile.empty() )
		// File not opened
		return false;

	assert( (this) != nullptr );

	std::for_each( m_oFile.begin(), m_oFile.end(), Flusher() );

	m_nUnflushed = 0;

	return true;
}

//////////////////////////////////////////////////////////////////////
// CFragmentedFile close

void CFragmentedFile::Close()
{
	if ( m_oFile.empty() )
		return;

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	// Close own handles
	std::for_each( m_oFile.begin(), m_oFile.end(), Releaser() );

	m_nUnflushed = 0;
}

//////////////////////////////////////////////////////////////////////
// CFragmentedFile clear

void CFragmentedFile::Clear()
{
	if ( m_oFile.empty() )
		return;

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	Close();

	m_oFile.clear();
}

bool CFragmentedFile::SetSize(uint64_t nSize)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	if ( m_oFile.empty() )
		// File is not opened
		return true;

	// Erase tail if any
	if ( ! m_oFList.empty() )
		m_oFList.erase( Fragments::Fragment( nSize, SIZE_UNKNOWN ) );

	m_oFList.ensure( nSize );

	uint64_t nFileSize = 0;
	for ( CVirtualFile::iterator i = m_oFile.begin(); i != m_oFile.end(); ++i )
	{
		CVirtualFilePart& file = (*i);

		if ( file.m_nSize == SIZE_UNKNOWN )
		{
			assert( nFileSize < nSize );	// Too short?
			if ( nFileSize < nSize )
				file.m_nSize = nSize - nFileSize;
			assert( ++i == m_oFile.end() ); // Last file only
			break;
		}
		nFileSize += file.m_nSize;
	}

	assert( (this) != nullptr );

	return true;
}

//////////////////////////////////////////////////////////////////////
// CFragmentedFile make complete

bool CFragmentedFile::MakeComplete()
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	assert( (this) != nullptr );

	if ( m_oFList.empty() )
		// No incomplete parts left
		return true;

	if ( m_oFile.empty() )
		// File is not opened
		return false;

	m_oFList.clear();

	if ( m_oFList.limit() == SIZE_UNKNOWN )
		// Unknown size
		return true;

	std::for_each( m_oFile.begin(), m_oFile.end(), Completer() );

	return true;
}

//////////////////////////////////////////////////////////////////////
// CFragmentedFile serialize
// Phase 2：主入口 SaveLoad，Serialize 是薄壳代理

//////////////////////////////////////////////////////////////////////
// CFragmentedFile write some data to a range

bool CFragmentedFile::Write(uint64_t nOffset, const void * pData, uint64_t nLength, uint64_t* pnWritten)
{
	if ( nLength == 0 )
		// No data to write
		return true;

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	assert( (this) != nullptr );

	Fragments::Fragment oMatch( nOffset, nOffset + nLength );
	Fragments::List::const_iterator_pair pMatches = m_oFList.equal_range( oMatch );
		if ( pMatches.first == pMatches.second )
			// Empty range
			return false;

	uint64_t nProcessed = 0;

	if ( pData )
	{
		for ( ; pMatches.first != pMatches.second; ++pMatches.first )
		{
			uint64_t nStart = std::max( pMatches.first->begin(), oMatch.begin() );
			uint64_t nToWrite = std::min( pMatches.first->end(), oMatch.end() ) - nStart;

			const char* pSource
				= static_cast< const char* >( pData ) + ( nStart - oMatch.begin() );

			uint64_t nWritten = 0;
			if ( ! VirtualWrite( nStart, pSource, nToWrite, &nWritten ) )
				// Write error
				return false;

			if ( pnWritten )
				*pnWritten += nWritten;

			nProcessed += nWritten;
		}

		m_nUnflushed += nProcessed;
	}
	else
	{
		for ( ; pMatches.first != pMatches.second; ++pMatches.first )
		{
			uint64_t nStart = std::max( pMatches.first->begin(), oMatch.begin() );
			uint64_t nToWrite = std::min( pMatches.first->end(), oMatch.end() ) - nStart;

			VirtualSparse( nStart, nToWrite );
		}
	}
	m_oFList.erase( oMatch );
	return nProcessed > 0;
}

//////////////////////////////////////////////////////////////////////
// CFragmentedFile read some data from a range

bool CFragmentedFile::Read(uint64_t nOffset, void * pData, uint64_t nLength, uint64_t* pnRead)
{
	if ( nLength == 0 )
		// No data to read
		return true;

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	assert( (this) != nullptr );

	if ( DoesRangeOverlap( nOffset, nLength ) )
		// No data available yet
		return false;

	return VirtualRead( nOffset, (char*)pData, nLength, pnRead );
}

bool CFragmentedFile::VirtualRead(uint64_t nOffset, char* pBuffer, uint64_t nBuffer, uint64_t* pnRead)
{
	assert( nBuffer != 0 && nBuffer != SIZE_UNKNOWN );
	assert( pBuffer != nullptr );

	// Find first file
	CVirtualFile::const_iterator i = FindFirstGreater( m_oFile, nOffset );
	if ( i != m_oFile.begin() )
		--i;

	if ( pnRead )
		*pnRead = 0;

	for ( ; nBuffer; ++i )
	{
		if ( i == m_oFile.end() )
			// EOF
			return false;
		const CVirtualFilePart& file = (*i);
		if ( file.m_nOffset > nOffset )
			// EOF
			return false;
		uint64_t nPartOffset = ( nOffset - file.m_nOffset );
		if ( file.m_nSize < nPartOffset )
			// EOF
			return false;
		uint64_t nPartLength = std::min( nBuffer, file.m_nSize - nPartOffset );
		if ( ! nPartLength )
			// Skip zero length files
			continue;

		uint64_t nRead = 0;
		if ( ! file.m_pFile )
			return false;
		if ( ! file.m_pFile->Read( nPartOffset, pBuffer, nPartLength, &nRead ) )
			return false;

		pBuffer += nRead;
		nOffset += nRead;
		nBuffer -= nRead;
		if ( pnRead )
			*pnRead += nRead;

		if ( nRead != nPartLength )
			// EOF
			return false;
	}

	return true;
}

bool CFragmentedFile::VirtualWrite(uint64_t nOffset, const char* pBuffer, uint64_t nBuffer, uint64_t* pnWritten)
{
	assert( nBuffer != 0 && nBuffer != SIZE_UNKNOWN );
	assert( pBuffer != nullptr );

	// Find first file
	CVirtualFile::const_iterator i = FindFirstGreater( m_oFile, nOffset );
	if ( i != m_oFile.begin() )
		--i;

	if ( pnWritten )
		*pnWritten = 0;

	for ( ; nBuffer; ++i )
	{
		if ( i == m_oFile.end() )
			// EOF
			return false;
		const CVirtualFilePart& file = (*i);
		if ( file.m_nOffset > nOffset )
			// EOF
			return false;
		uint64_t nPartOffset = ( nOffset - file.m_nOffset );
		if ( file.m_nSize < nPartOffset )
			// EOF
			return false;
		uint64_t nPartLength = std::min( nBuffer, file.m_nSize - nPartOffset );
		if ( ! nPartLength )
			// Skip zero length files
			continue;

		uint64_t nWritten = 0;
		if ( ! file.m_bWrite )
			// Skip read only files
			nWritten = nPartLength;
		else
		{
			if ( ! file.m_pFile )
				return false;
			if ( ! file.m_pFile->Write( nPartOffset, pBuffer, nPartLength, &nWritten ) )
				return false;
		}

		pBuffer += nWritten;
		nOffset += nWritten;
		nBuffer -= nWritten;

		if ( pnWritten )
			*pnWritten += nWritten;

		if ( nWritten != nPartLength )
			// EOF
			return false;
	}

	return true;
}

bool CFragmentedFile::VirtualSparse(uint64_t nOffset, uint64_t nLength)
{

	// Find first file
	CVirtualFile::const_iterator i = FindFirstGreater( m_oFile, nOffset );
	if ( i != m_oFile.begin() )
		--i;

	for ( ; nLength; ++i )
	{
		if ( i == m_oFile.end() )
			// EOF
			return false;
		const CVirtualFilePart& file = (*i);
		if ( file.m_nOffset > nOffset )
			// EOF
			return false;
		uint64_t nPartOffset = ( nOffset - file.m_nOffset );
		if ( file.m_nSize < nPartOffset )
			// EOF
			return false;
		uint64_t nPartLength = std::min( nLength, file.m_nSize - nPartOffset );
		if ( ! nPartLength )
			// Skip zero length files
			continue;

		if ( file.m_bWrite )
		{
			if ( ! file.m_pFile )
				return false;

			file.m_pFile->ExtendSize( nPartOffset + nPartLength );
		}

		nOffset += nPartLength;
		nLength -= nPartLength;
	}

	return true;
}
//////////////////////////////////////////////////////////////////////
// CFragmentedFile invalidate a range

uint64_t CFragmentedFile::InvalidateRange(uint64_t nOffset, uint64_t nLength)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	return m_oFList.insert( Fragments::Fragment( nOffset, nOffset + nLength ) );
}

bool CFragmentedFile::EnsureWrite()
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	return ( std::count_if( m_oFile.begin(), m_oFile.end(),
		EnsureWriter() ) == (int32_t)m_oFile.size() );
}

//////////////////////////////////////////////////////////////////////
// CFragmentedFile XML persistence

void CFragmentedFile::ToXML(tinyxml2::XMLElement* pNode)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	tinyxml2::XMLElement* pFragments = (pNode)->InsertNewChildElement( "fragments" );
	(pFragments)->SetAttribute( "total", (uint64_t)((uint64_t)m_oFList.limit()) );
	(pFragments)->SetAttribute( "remaining", (uint64_t)((uint64_t)m_oFList.length_sum()) );

	for ( auto i = m_oFList.begin() ; i != m_oFList.end() ; ++i )
	{
		tinyxml2::XMLElement* pRange = (pFragments)->InsertNewChildElement( "range" );
		(pRange)->SetAttribute( "begin", (uint64_t)((uint64_t)(*i).begin()) );
		(pRange)->SetAttribute( "length", (uint64_t)((uint64_t)(*i).size()) );
	}

	if ( ! m_oFile.empty() )
	{
		tinyxml2::XMLElement* pParts = (pNode)->InsertNewChildElement( "parts" );

		for ( CVirtualFile::const_iterator i = m_oFile.begin() ; i != m_oFile.end() ; ++i )
		{
			const CVirtualFilePart& part = *i;
			tinyxml2::XMLElement* pPart = (pParts)->InsertNewChildElement( "part" );
			{ std::string strVal = Conv::Utf8( part.m_sPath ); if ( !strVal.empty() ) (pPart)->SetAttribute( "path", strVal.c_str() ); };
			(pPart)->SetAttribute( "offset", (uint64_t)((uint64_t)part.m_nOffset) );
			(pPart)->SetAttribute( "size", (uint64_t)((uint64_t)part.m_nSize) );
			(pPart)->SetAttribute( "write", part.m_bWrite != false );
			{ std::string strVal = Conv::Utf8( part.m_sName ); if ( !strVal.empty() ) (pPart)->SetAttribute( "name", strVal.c_str() ); };
			(pPart)->SetAttribute( "priority", part.m_nPriority );
		}
	}
}

bool CFragmentedFile::FromXML(const tinyxml2::XMLElement* pNode)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	if ( pNode == nullptr )
		return false;

	const tinyxml2::XMLElement* pFragments = (pNode)->FirstChildElement( "fragments" );
	if ( pFragments == nullptr )
		return false;

	uint64_t nTotal = (pFragments)->Unsigned64Attribute( "total" );
	uint64_t nRemaining = (pFragments)->Unsigned64Attribute( "remaining" );

	{
		Fragments::List oNewRange( nTotal );
		m_oFList.swap( oNewRange );
	}

	for ( const tinyxml2::XMLElement* pRange = pFragments->FirstChildElement( "range" ) ;
		pRange != nullptr ; pRange = pRange->NextSiblingElement( "range" ) )
	{
		uint64_t nBegin = (pRange)->Unsigned64Attribute( "begin" );
		uint64_t nLength = (pRange)->Unsigned64Attribute( "length" );
		if ( nBegin + nLength < nBegin || nBegin + nLength > nTotal )
			return false;

		m_oFList.insert( m_oFList.end(), Ranges::Range< uint64_t >( nBegin, nBegin + nLength ) );
	}

	if ( m_oFList.length_sum() != nRemaining )
		return false;

	const tinyxml2::XMLElement* pParts = (pNode)->FirstChildElement( "parts" );
	if ( pParts != nullptr )
	{
		for ( const tinyxml2::XMLElement* pPart = pParts->FirstChildElement( "part" ) ;
			pPart != nullptr ; pPart = pPart->NextSiblingElement( "part" ) )
		{
			std::wstring sPath = Conv::Wide( (pPart)->Attribute( "path" ) );
			uint64_t nOffset = (pPart)->Unsigned64Attribute( "offset" );
			uint64_t nLength = (pPart)->Unsigned64Attribute( "size", (uint64_t)SIZE_UNKNOWN );
			bool bWrite = (pPart)->BoolAttribute( "write", false ) ? true : false;
			std::wstring sName = Conv::Wide( (pPart)->Attribute( "name" ) );
			int32_t nPriority = (int32_t)(pPart)->IntAttribute( "priority", prNormal );

			if ( sPath.empty() || sName.empty() ||
				nPriority < prNotWanted || nPriority > prHigh )
				return false;

			if ( ! Open( sPath.c_str(), nOffset, nLength, bWrite, sName.c_str(), nPriority ) )
			{
				return false;
			}
		}
	}

	return true;
}
