#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "DownloadSource.h"
#include "DownloadWithFile.h"
#include "Downloads.h"
#include "Library.h"
#include "LibraryBuilder.h"
#include "LibraryHistory.h"
#include <tinyxml2.h>
#include "ValueConv.h"

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile construction

CDownloadWithFile::CDownloadWithFile()
	: m_bVerify		( TRI_UNKNOWN )
	, m_tReceived	( uv_hrtime() - (uint64_t)Settings.Downloads.StarveTimeout * 1000000ull + (uint64_t)Settings.Connection.TimeoutTraffic * 1000000ull )
	, m_pFile		( new CFragmentedFile )
	, m_nFileError	( 0 )
{
	if ( m_pFile ) m_pFile->SetDownload( static_cast< CDownload*>( this ) );
}

CDownloadWithFile::~CDownloadWithFile()
{
	if ( m_pFile )
	{
		CFragmentedFile* pOld = m_pFile;
		m_pFile = nullptr;
		pOld->Release();
	}
}

bool CDownloadWithFile::IsValid() const
{
	return m_pFile && m_pFile->IsValid();
}

bool CDownloadWithFile::IsFileOpen() const
{
	return m_pFile && m_pFile->IsOpen();
}

Fragments::List CDownloadWithFile::GetFullFragmentList() const
{
	return m_pFile ? m_pFile->GetFullFragmentList() : Fragments::List( 0 );
}

Fragments::List CDownloadWithFile::GetEmptyFragmentList() const
{
	return m_pFile ? m_pFile->GetEmptyFragmentList() : Fragments::List( 0 );
}

CFragmentedFile* CDownloadWithFile::GetFile()
{
	if ( m_pFile ) m_pFile->AddRef();
	return m_pFile;
}

bool CDownloadWithFile::FindByPath(const std::wstring& sPath) const
{
	return m_pFile && m_pFile->FindByPath( sPath );
}

// Get amount of subfiles
uint32_t CDownloadWithFile::GetFileCount() const
{
	return m_pFile ? m_pFile->GetCount() : 0;
}

// Get subfile offset
uint64_t CDownloadWithFile::GetOffset(uint32_t nIndex) const
{
	return m_pFile ? m_pFile->GetOffset( nIndex ) : 0;
}

// Get subfile length
uint64_t CDownloadWithFile::GetLength(uint32_t nIndex) const
{
	return m_pFile ? m_pFile->GetLength( nIndex ) : SIZE_UNKNOWN;
}

// Get path of subfile
std::wstring CDownloadWithFile::GetPath(uint32_t nIndex) const
{
	return m_pFile ? m_pFile->GetPath( nIndex ) : std::wstring();
}

// Get original name of subfile
std::wstring CDownloadWithFile::GetName(uint32_t nIndex) const
{
	return m_pFile ? m_pFile->GetName( nIndex ) : std::wstring();
}

// Get completed size of subfile (in bytes)
uint64_t CDownloadWithFile::GetCompleted(uint32_t nIndex) const
{
	return m_pFile ? m_pFile->GetCompleted( nIndex ) : 0;
}

// Select subfile (with user interaction)
int32_t CDownloadWithFile::SelectFile(std::unique_lock< std::recursive_timed_mutex >* pLock) const
{
	return m_pFile ? m_pFile->SelectFile( pLock ) : -1;
}

// Get last file/disk operation error
uint32_t CDownloadWithFile::GetFileError() const
{
	return m_nFileError;
}

// Get more information about last file/disk operation error
const std::wstring& CDownloadWithFile::GetFileErrorString() const
{
	return m_sFileError;
}

// Set file/disk error status
void CDownloadWithFile::SetFileError(uint32_t nFileError, const wchar_t* szFileError)
{
	m_nFileError = nFileError;
	m_sFileError = szFileError;
}

// Clear file/disk error status
void CDownloadWithFile::ClearFileError()
{
	m_nFileError = 0;
	m_sFileError.clear();
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile open the file

bool CDownloadWithFile::Open(const CShareazaFile* pFile)
{
	if ( m_pFile )
	{
		ClearFileError();

		if ( m_pFile->Open( pFile, ! IsCompleted() ) )
			return true;

		SetFileError( m_pFile->GetFileError(), m_pFile->GetFileErrorString().c_str() );
	}
	return false;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile open the file

bool CDownloadWithFile::Open(const CBTInfo& pBTInfo)
{
	if ( m_pFile )
	{
		ClearFileError();

		if ( m_pFile->Open( pBTInfo, ! IsCompleted() ) )
			return true;

		SetFileError( m_pFile->GetFileError(), m_pFile->GetFileErrorString().c_str() );
	}
	return false;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile close the file

void CDownloadWithFile::CloseFile()
{
	if ( m_pFile )
		m_pFile->Close();
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile clear the file

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile attach the file

void CDownloadWithFile::AttachFile(CFragmentedFile* pFile)
{
	if ( pFile && m_pFile == pFile )
	{
		m_pFile = nullptr;
		pFile->Release();
	}
	else
	{
		CFragmentedFile* pOld = m_pFile;
		m_pFile = pFile;
		if ( pOld ) pOld->Release();
	}

	if ( m_pFile )
		m_pFile->SetDownload( static_cast< CDownload*>( this ) );
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile delete the file

void CDownloadWithFile::DeleteFile()
{
	assert( ! IsTasking() );

	if ( m_pFile )
	{
		m_pFile->Delete();
		CFragmentedFile* pOld = m_pFile;
		m_pFile = nullptr;
		pOld->Release();
	}

	SetModified();
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile rename the file

bool CDownloadWithFile::Rename(const std::wstring& strName)
{
	std::wstring strNewName = SafeFilename( strName );

	// Don't bother if renaming to same name.
	if ( m_sName == strNewName )
		return false;

	// Rename fragmented files
	if ( m_pFile )
	{
		const uint32_t nCount = m_pFile->GetCount();
		for( uint32_t nIndex = 0; nIndex < nCount; ++nIndex )
		{
			std::wstring strFragmentName = m_pFile->GetName( nIndex ), strLeftover;
			if ( ! strFragmentName.empty() )
			{
				const size_t nPos = RazaFindFirstPathSep( strFragmentName );
				if ( nPos != std::wstring::npos )
				{
					strLeftover = strFragmentName.substr( std::min( size_t(  nPos  ), strFragmentName.size() ) );
					strFragmentName = strFragmentName.substr( 0,  nPos  );
				}

				if ( RazaStrICmp( strFragmentName.c_str(), m_sName.c_str() ) == 0 )
					strFragmentName = strNewName + strLeftover;
				else
					strFragmentName = strNewName + L"\\" + strFragmentName + strLeftover;

				m_pFile->SetName( nIndex, strFragmentName.c_str() );
			}
		}
	}

	// Set new name
	m_sName = strNewName;
	SetModified();

	return true;
}

// Move file(s) to destination. Returns 0 on success or file error number.
uint32_t CDownloadWithFile::MoveFile(const wchar_t* pszDestination, RazaProgressRoutine lpProgressRoutine, CDownloadTask* pTask)
{
	assert( IsMoving() );

	uint32_t ret = 0;
	if ( m_pFile )
	{
		uint32_t nCount = m_pFile->GetCount();
		for( uint32_t nIndex = 0; nIndex < nCount; ++nIndex )
		{
			ret = m_pFile->Move( nIndex, pszDestination, lpProgressRoutine, pTask );
			if ( ret != 0 )
				break;

			// Save download every move
			static_cast< CDownload* >( this )->Save();

			std::wstring sPath = m_pFile->GetPath( nIndex );

			MarkFileAsDownload( sPath.c_str() );

			LibraryBuilder.RequestPriority( sPath.c_str() );

			if ( nCount == 1 )
			{
				// Update with download hashes single-file download only
				LibraryHistory.Add( sPath.c_str(), static_cast< CDownload* >( this ) );
			}
		}
	}
	else
		ret = ENOENT;

	if ( ret == 0 )
		wprintf( L"Moved \"%s\" to \"%s\", download complete.\n", GetDisplayName().c_str(), pszDestination );
	else
	{
		std::wstring strMessage;
		strMessage = std::format( L"Couldn't move download \"{{}}\" to \"{{}}\". Check that the incomplete file is not in use, and that your downloads folder exists and is writable.", GetDisplayName().c_str(), pszDestination );
	}
	
	if ( Settings.Downloads.ClearSourcesAfter )
		ClearSources();

	return ret;
}

bool CDownloadWithFile::FlushFile()
{
	return m_pFile && m_pFile->Flush();
}

bool CDownloadWithFile::IsComplete() const
{
	return m_pFile && m_pFile->IsComplete();
}

bool CDownloadWithFile::IsRemaining() const
{
	return m_pFile && m_pFile->IsOpen() && ! m_pFile->IsComplete();
}

bool CDownloadWithFile::ReadFile(uint64_t nOffset, void * pData, uint64_t nLength, uint64_t* pnRead)
{
	return m_pFile && m_pFile->Read( nOffset, pData, nLength, pnRead );
}

bool CDownloadWithFile::WriteFile(uint64_t nOffset, const void * pData, uint64_t nLength, uint64_t* pnWritten)
{
	return m_pFile && m_pFile->Write( nOffset, pData, nLength, pnWritten );
}

uint64_t CDownloadWithFile::InvalidateFileRange(uint64_t nOffset, uint64_t nLength)
{
	return m_pFile && m_pFile->InvalidateRange( nOffset, nLength );
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile statistics

float CDownloadWithFile::GetProgress() const
{
	if ( m_nSize == 0 || m_nSize == SIZE_UNKNOWN ) return 0;
	uint64_t nComplete = GetVolumeComplete();
	if ( m_nSize == nComplete ) return 100.0f;
	return float( nComplete * 10000 / m_nSize ) / 100.0f;
}

uint64_t CDownloadWithFile::GetVolumeComplete() const
{
	if ( m_pFile )
	{
		if ( m_pFile->IsValid() )
		{
			uint64_t nCompleted = m_pFile->GetCompleted();
			if ( nCompleted != SIZE_UNKNOWN )
				return nCompleted;
		}
		else
			return 0;
	}
	return m_nSize;
}

uint64_t CDownloadWithFile::GetVolumeRemaining() const
{
	if ( m_pFile )
	{
		if ( m_pFile->IsValid() )
			return m_pFile->GetRemaining();
		else
			return m_nSize;
	}
	return 0;
}

uint32_t CDownloadWithFile::GetTimeRemaining() const
{
	uint64_t nRemaining	= GetVolumeRemaining();
	uint32_t nSpeed		= GetAverageSpeed();
	if ( nSpeed == 0 || nRemaining == SIZE_UNKNOWN ) return 0xFFFFFFFF;
	uint64_t nTimeRemaining = nRemaining / nSpeed;
	return ( ( nTimeRemaining > 0xFFFFFFFF ) ? 0xFFFFFFFF : (uint32_t)nTimeRemaining );
}

std::wstring CDownloadWithFile::GetDisplayName() const
{
	if ( m_sName.length() ) return m_sName;

	std::wstring strName;

	if ( m_oSHA1 )
		strName = m_oSHA1.toShortUrn();
	else if ( m_oTiger )
		strName = m_oTiger.toShortUrn();
	else if ( m_oED2K )
		strName = m_oED2K.toShortUrn();
	else if ( m_oBTH )
		strName = m_oBTH.toShortUrn();
	else if ( m_oMD5 )
		strName = m_oMD5.toShortUrn();
	else
		strName = L"Unknown File";

	return strName;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile check if a byte position is empty

bool CDownloadWithFile::IsPositionEmpty(uint64_t nOffset)
{
	return m_pFile && m_pFile->IsValid() &&
		m_pFile->IsPositionRemaining( nOffset );
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile get a string of available ranges

bool CDownloadWithFile::GetAvailableRanges(std::wstring& strRanges) const
{
	strRanges.clear();

	if ( !m_pFile || !m_pFile->IsValid() )
		return false;

	Fragments::List oAvailable( inverse( GetEmptyFragmentList() ) );
	if ( oAvailable.empty() )
		return false;

	std::wstring strRange;
	strRanges = L"bytes ";
	Fragments::List::const_iterator pItr = oAvailable.begin();
	const Fragments::List::const_iterator pEnd = oAvailable.end();
	for ( ; pItr != pEnd && strRanges.length() < HTTP_HEADER_MAX_LINE - 256
		; ++pItr )
	{
		strRange = std::format( L"{}-{},",  pItr->begin(),  pItr->end() - 1  );
		strRanges += strRange;
	}

	strRanges.erase( strRanges.find_last_not_of( L',' ) + 1 );

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile clip a range to valid portions

bool CDownloadWithFile::ClipUploadRange(uint64_t nOffset, uint64_t& nLength) const
{
	if ( ! m_pFile || ! m_pFile->IsValid() )
		return false;

	if ( nOffset >= m_nSize )
		return false;

	if ( m_pFile->IsPositionRemaining( nOffset ) )
		return false;

	if ( nOffset + nLength > m_nSize )
		nLength = m_nSize - nOffset;

	Fragments::Fragment oMatch( nOffset, nOffset + nLength );
	Fragments::List oList( GetEmptyFragmentList() );
	Fragments::List::const_iterator_pair pMatches = oList.equal_range( oMatch );

	if ( pMatches.first != pMatches.second )
	{
		if ( pMatches.first->begin() <= nOffset )
			nLength = 0;
		else
			nLength = pMatches.first->end() - nOffset;
	}

	return nLength > 0;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile select a random range of available data

bool CDownloadWithFile::GetRandomRange(uint64_t& nOffset, uint64_t& nLength) const
{
	if ( ! m_pFile || ! m_pFile->IsValid() )
		return false;

	if ( m_pFile->GetCompleted() == 0 ) return false;

	Fragments::List oFilled = inverse( GetEmptyFragmentList() );
	Fragments::List::const_iterator pRandom = oFilled.random_range();

	nOffset = pRandom->begin();
	nLength = pRandom->size();

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile submit data

bool CDownloadWithFile::SubmitData(uint64_t nOffset, uint8_t* pData, uint64_t nLength)
{
	SetModified();
	m_tReceived = uv_hrtime();

	return WriteFile( nOffset, pData, nLength, nullptr );
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile erase a range

bool CDownloadWithFile::SetSize(uint64_t nSize)
{
	m_nSize = nSize;
	return m_pFile && m_pFile->SetSize( nSize );
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile make the file appear complete

bool CDownloadWithFile::MakeComplete()
{
	return m_pFile && m_pFile->MakeComplete();
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile append intrinsic metadata

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile serialize

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile verification handler

bool CDownloadWithFile::OnVerify(const CLibraryFile* pFile, TRISTATE bVerified)
{
	if ( ! pFile || ! m_pFile || ! m_pFile->FindByPath( pFile->GetPath() ) )
		return false;

	if ( bVerified != TRI_UNKNOWN )
		m_bVerify = bVerified;

	SetModified();

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile XML persistence

void CDownloadWithFile::ToXML(tinyxml2::XMLElement* pNode)
{
	CDownloadWithSources::ToXML( pNode );

	if ( m_pFile == nullptr )
		return;

	// Restore original filename added in nVersion == 41
	{
		uint32_t nIndex = 0;
		if ( static_cast< CDownload* >( this )->IsTorrent() )
		{
			CBTInfo& oInfo = static_cast< CDownload* >( this )->m_pTorrent;
			for ( CBTInfo::CBTFile* pBTFile : oInfo.m_pFiles )
			{
				const uint32_t nFileIndex = nIndex++;
				if ( m_pFile && m_pFile->GetName( nFileIndex ).empty() )
					m_pFile->SetName( nFileIndex, pBTFile->m_sPath.c_str() );
			}
		}
		else
			if ( m_pFile && m_pFile->GetName( nIndex ).empty() )
				m_pFile->SetName( nIndex, m_sName.c_str() );
	}

	m_pFile->ToXML( (pNode)->InsertNewChildElement( "file" ) );
}

bool CDownloadWithFile::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( ! CDownloadWithSources::FromXML( pNode ) )
		return false;

	if ( const tinyxml2::XMLElement* pFile = (pNode)->FirstChildElement( "file" ) )
	{
		if ( m_pFile == nullptr || ! m_pFile->FromXML( pFile ) )
			return false;
	}
	else
	{
		CloseFile();
	}

	return true;
}
