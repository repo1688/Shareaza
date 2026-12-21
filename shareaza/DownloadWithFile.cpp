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
	, m_tReceived	( GetTickCount() - Settings.Downloads.StarveTimeout + Settings.Connection.TimeoutTraffic )
	, m_pFile		( new CFragmentedFile )
	, m_nFileError	( ERROR_SUCCESS )
{
	if ( m_pFile.get() ) m_pFile->SetDownload( static_cast< CDownload*>( this ) );
}

CDownloadWithFile::~CDownloadWithFile()
{
}

BOOL CDownloadWithFile::IsValid() const
{
	return m_pFile.get() && m_pFile->IsValid();
}

BOOL CDownloadWithFile::IsFileOpen() const
{
	return m_pFile.get() && m_pFile->IsOpen();
}

Fragments::List CDownloadWithFile::GetFullFragmentList() const
{
	return m_pFile.get() ? m_pFile->GetFullFragmentList() : Fragments::List( 0 );
}

Fragments::List CDownloadWithFile::GetEmptyFragmentList() const
{
	return m_pFile.get() ? m_pFile->GetEmptyFragmentList() : Fragments::List( 0 );
}

CFragmentedFile* CDownloadWithFile::GetFile()
{
	if ( m_pFile.get() ) m_pFile->AddRef();
	return m_pFile.get();
}

BOOL CDownloadWithFile::FindByPath(const std::wstring& sPath) const
{
	return m_pFile.get() && m_pFile->FindByPath( sPath );
}

// Get amount of subfiles
uint32_t CDownloadWithFile::GetFileCount() const
{
	return m_pFile.get() ? m_pFile->GetCount() : 0;
}

// Get subfile offset
QWORD CDownloadWithFile::GetOffset(uint32_t nIndex) const
{
	return m_pFile.get() ? m_pFile->GetOffset( nIndex ) : 0;
}

// Get subfile length
QWORD CDownloadWithFile::GetLength(uint32_t nIndex) const
{
	return m_pFile.get() ? m_pFile->GetLength( nIndex ) : SIZE_UNKNOWN;
}

// Get path of subfile
std::wstring CDownloadWithFile::GetPath(uint32_t nIndex) const
{
	return m_pFile.get() ? m_pFile->GetPath( nIndex ) : std::wstring();
}

// Get original name of subfile
std::wstring CDownloadWithFile::GetName(uint32_t nIndex) const
{
	return m_pFile.get() ? m_pFile->GetName( nIndex ) : std::wstring();
}

// Get completed size of subfile (in bytes)
QWORD CDownloadWithFile::GetCompleted(uint32_t nIndex) const
{
	return m_pFile.get() ? m_pFile->GetCompleted( nIndex ) : 0;
}

// Select subfile (with user interaction)
int32_t CDownloadWithFile::SelectFile(CRazaSingleLock* pLock) const
{
	return m_pFile.get() ? m_pFile->SelectFile( pLock ) : -1;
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
	m_nFileError = ERROR_SUCCESS;
	m_sFileError.clear();
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile open the file

BOOL CDownloadWithFile::Open(const CShareazaFile* pFile)
{
	if ( m_pFile.get() )
	{
		ClearFileError();

		if ( m_pFile->Open( pFile, ! IsCompleted() ) )
			return TRUE;

		SetFileError( m_pFile->GetFileError(), m_pFile->GetFileErrorString().c_str() );
	}
	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile open the file

BOOL CDownloadWithFile::Open(const CBTInfo& pBTInfo)
{
	if ( m_pFile.get() )
	{
		ClearFileError();

		if ( m_pFile->Open( pBTInfo, ! IsCompleted() ) )
			return TRUE;

		SetFileError( m_pFile->GetFileError(), m_pFile->GetFileErrorString().c_str() );
	}
	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile close the file

void CDownloadWithFile::CloseFile()
{
	if ( m_pFile.get() )
		m_pFile->Close();
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile clear the file

void CDownloadWithFile::ClearFile()
{
	if ( m_pFile.get() )
		m_pFile->Clear();
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile attach the file

void CDownloadWithFile::AttachFile(CFragmentedFile* pFile)
{
	if ( pFile && m_pFile.get() == pFile )
		pFile->Release();
	else
		m_pFile.reset( pFile );

	if ( m_pFile.get() )
		m_pFile->SetDownload( static_cast< CDownload*>( this ) );
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile delete the file

void CDownloadWithFile::DeleteFile()
{
	assert( ! IsTasking() );

	if ( m_pFile.get() )
	{
		m_pFile->Delete();
		m_pFile.reset();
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
	if ( m_pFile.get() )
	{
		const uint32_t nCount = m_pFile->GetCount();
		for( uint32_t nIndex = 0; nIndex < nCount; ++nIndex )
		{
			std::wstring strFragmentName = m_pFile->GetName( nIndex ), strLeftover;
			if ( ! strFragmentName.empty() )
			{
				int32_t nPos = strFragmentName.find(  L'\\'  );
				if ( nPos != -1 )
				{
					strLeftover = strFragmentName.substr( (std::min)( size_t(  nPos  ), strFragmentName.size() ) );
					strFragmentName = strFragmentName.substr( 0,  nPos  );
				}

				if ( _wcsicmp( strFragmentName.c_str(), m_sName.c_str() ) == 0 )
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
uint32_t CDownloadWithFile::MoveFile(const wchar_t* pszDestination, LPPROGRESS_ROUTINE lpProgressRoutine, CDownloadTask* pTask)
{
	assert( IsMoving() );

	uint32_t ret = ERROR_SUCCESS;
	if ( m_pFile.get() )
	{
		uint32_t nCount = m_pFile->GetCount();
		for( uint32_t nIndex = 0; nIndex < nCount; ++nIndex )
		{
			ret = m_pFile->Move( nIndex, pszDestination, lpProgressRoutine, pTask );
			if ( ret != ERROR_SUCCESS )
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
		ret = ERROR_FILE_NOT_FOUND;

	if ( ret == ERROR_SUCCESS )
		wprintf( L"Moved \"%s\" to \"%s\", download complete.\n", GetDisplayName().c_str(), pszDestination );
	else
	{
		std::wstring strMessage;
		strMessage = std::format( L"Couldn't move download \"{{}}\" to \"{{}}\". Check that the incomplete file is not in use, and that your downloads folder exists and is writable.", GetDisplayName().c_str(), pszDestination );
		wprintf( L"%s\n", (  strMessage + L" " + GetErrorString( ret )  ).c_str() );
	}
	
	if ( Settings.Downloads.ClearSourcesAfter )
		ClearSources();

	return ret;
}

BOOL CDownloadWithFile::FlushFile()
{
	return m_pFile.get() && m_pFile->Flush();
}

BOOL CDownloadWithFile::IsComplete() const
{
	return m_pFile.get() && m_pFile->IsComplete();
}

BOOL CDownloadWithFile::IsRemaining() const
{
	return m_pFile.get() && m_pFile->IsOpen() && ! m_pFile->IsComplete();
}

BOOL CDownloadWithFile::ReadFile(QWORD nOffset, LPVOID pData, QWORD nLength, QWORD* pnRead)
{
	return m_pFile.get() && m_pFile->Read( nOffset, pData, nLength, pnRead );
}

BOOL CDownloadWithFile::WriteFile(QWORD nOffset, LPCVOID pData, QWORD nLength, QWORD* pnWritten)
{
	return m_pFile.get() && m_pFile->Write( nOffset, pData, nLength, pnWritten );
}

QWORD CDownloadWithFile::InvalidateFileRange(QWORD nOffset, QWORD nLength)
{
	return m_pFile.get() && m_pFile->InvalidateRange( nOffset, nLength );
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile statistics

float CDownloadWithFile::GetProgress() const
{
	if ( m_nSize == 0 || m_nSize == SIZE_UNKNOWN ) return 0;
	QWORD nComplete = GetVolumeComplete();
	if ( m_nSize == nComplete ) return 100.0f;
	return float( nComplete * 10000 / m_nSize ) / 100.0f;
}

QWORD CDownloadWithFile::GetVolumeComplete() const
{
	if ( m_pFile.get() )
	{
		if ( m_pFile->IsValid() )
		{
			QWORD nCompleted = m_pFile->GetCompleted();
			if ( nCompleted != SIZE_UNKNOWN )
				return nCompleted;
		}
		else
			return 0;
	}
	return m_nSize;
}

QWORD CDownloadWithFile::GetVolumeRemaining() const
{
	if ( m_pFile.get() )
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
	QWORD nRemaining	= GetVolumeRemaining();
	uint32_t nSpeed		= GetAverageSpeed();
	if ( nSpeed == 0 || nRemaining == SIZE_UNKNOWN ) return 0xFFFFFFFF;
	QWORD nTimeRemaining = nRemaining / nSpeed;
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

BOOL CDownloadWithFile::IsPositionEmpty(QWORD nOffset)
{
	return m_pFile.get() && m_pFile->IsValid() &&
		m_pFile->IsPositionRemaining( nOffset );
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile get a string of available ranges

bool CDownloadWithFile::GetAvailableRanges(std::wstring& strRanges) const
{
	strRanges.clear();

	if ( !m_pFile.get() || !m_pFile->IsValid() )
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

BOOL CDownloadWithFile::ClipUploadRange(QWORD nOffset, QWORD& nLength) const
{
	if ( ! m_pFile.get() || ! m_pFile->IsValid() )
		return FALSE;

	if ( nOffset >= m_nSize )
		return FALSE;

	if ( m_pFile->IsPositionRemaining( nOffset ) )
		return FALSE;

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

BOOL CDownloadWithFile::GetRandomRange(QWORD& nOffset, QWORD& nLength) const
{
	if ( ! m_pFile.get() || ! m_pFile->IsValid() )
		return FALSE;

	if ( m_pFile->GetCompleted() == 0 ) return FALSE;

	Fragments::List oFilled = inverse( GetEmptyFragmentList() );
	Fragments::List::const_iterator pRandom = oFilled.random_range();

	nOffset = pRandom->begin();
	nLength = pRandom->size();

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile submit data

BOOL CDownloadWithFile::SubmitData(QWORD nOffset, LPBYTE pData, QWORD nLength)
{
	SetModified();
	m_tReceived = GetTickCount();

	return WriteFile( nOffset, pData, nLength, NULL );
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile erase a range

QWORD CDownloadWithFile::EraseRange(QWORD nOffset, QWORD nLength)
{
	if ( ! m_pFile.get() ) return 0;
	QWORD nCount = m_pFile->InvalidateRange( nOffset, nLength );
	if ( nCount > 0 ) SetModified();
	return nCount;
}

BOOL CDownloadWithFile::SetSize(QWORD nSize)
{
	m_nSize = nSize;
	return m_pFile.get() && m_pFile->SetSize( nSize );
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile make the file appear complete

BOOL CDownloadWithFile::MakeComplete()
{
	return m_pFile.get() && m_pFile->MakeComplete();
}

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile append intrinsic metadata

/*BOOL CDownloadWithFile::AppendMetadata()
{
	if ( !Settings.Library.VirtualFiles )
		return FALSE;

	if ( GetMetadata() == NULL ) return FALSE;
	CXMLElement* pXML = GetMetadata()->GetFirstElement();
	if ( pXML == NULL ) return FALSE;

	HANDLE hFile = CreateFile( m_sPath, GENERIC_READ | GENERIC_WRITE,
		FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
		NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
	VERIFY_FILE_ACCESS( hFile, m_sPath )
	if ( hFile == INVALID_HANDLE_VALUE ) return FALSE;

	std::wstring strURI = GetMetadata()->GetAttributeValue( CXMLAttribute::schemaName );
	BOOL bSuccess = FALSE;

	if ( CheckURI( strURI, CSchema::uriAudio ) )
	{
		if ( _tcsistr( m_sPath, _T(".mp3") ) != NULL )
		{
			bSuccess |= AppendMetadataID3v1( hFile, pXML );
		}
	}

	CloseHandle( hFile );

	return bSuccess;
}

BOOL CDownloadWithFile::AppendMetadataID3v1(HANDLE hFile, CXMLElement* pXML)
{
	DWORD nBytes;
	std::wstring str;

	ID3V1 pID3 = {};
	SetFilePointer( hFile, 0, NULL, FILE_BEGIN );

	if ( !::ReadFile( hFile, &pID3, 3, &nBytes, NULL ) )
		return FALSE;

	if ( memcmp( pID3.szTag, ID3V2_TAG, 3 ) == 0 )
		return FALSE;

	ZeroMemory( &pID3, sizeof(pID3) );
	SetFilePointer( hFile, -(int)sizeof(pID3), NULL, FILE_END );

	if ( !::ReadFile( hFile, &pID3, sizeof(pID3), &nBytes, NULL ) )
		return FALSE;

	if ( memcmp( pID3.szTag, ID3V1_TAG, 3 ) == 0 )
		return FALSE;

	ZeroMemory( &pID3, sizeof(pID3) );
	std::memcpy( pID3.szTag, ID3V1_TAG, 3 );

	str = pXML->GetAttributeValue( _T("title") );
	if ( str.GetLength() )
		strncpy( pID3.szSongname, CT2CA( str ), 30 );

	str = pXML->GetAttributeValue( _T("artist") );
	if ( str.GetLength() )
		strncpy( pID3.szArtist, CT2CA( str ), 30 );

	str = pXML->GetAttributeValue( _T("album") );
	if ( str.GetLength() )
		strncpy( pID3.szAlbum, CT2CA( str ), 30 );

	str = pXML->GetAttributeValue( _T("year") );
	if ( str.GetLength() )
		strncpy( pID3.szYear, CT2CA( str ), 4 );

	str = pXML->GetAttributeValue( _T("genre") );
	if ( str.GetLength() )
	{
		int nGenre = LibraryBuilder.LookupID3v1Genre( str );
		if ( nGenre != -1 )
			pID3.nGenre = static_cast< BYTE >( nGenre );
	}

	SetFilePointer( hFile, 0, NULL, FILE_END );
	::WriteFile( hFile, &pID3, sizeof(pID3), &nBytes, NULL );

	return TRUE;
}*/

//////////////////////////////////////////////////////////////////////
// CDownloadWithFile serialize



//////////////////////////////////////////////////////////////////////
// CDownloadWithFile verification handler

BOOL CDownloadWithFile::OnVerify(const CLibraryFile* pFile, TRISTATE bVerified)
{
	if ( ! pFile || ! m_pFile.get() || ! m_pFile->FindByPath( pFile->GetPath() ) )
		return FALSE;

	if ( bVerified != TRI_UNKNOWN )
		m_bVerify = bVerified;

	SetModified();

	return TRUE;
}


//////////////////////////////////////////////////////////////////////
// CDownloadWithFile XML persistence

void CDownloadWithFile::ToXML(tinyxml2::XMLElement* pNode)
{
	CDownloadWithSources::ToXML( pNode );

	if ( m_pFile.get() == NULL )
		return;

	// Restore original filename added in nVersion == 41
	{
		uint32_t nIndex = 0;
		if ( static_cast< CDownload* >( this )->IsTorrent() )
		{
			CBTInfo& oInfo = static_cast< CDownload* >( this )->m_pTorrent;
			for ( POSITION pos = oInfo.m_pFiles.GetHeadPosition() ; pos ; ++nIndex )
			{
				CBTInfo::CBTFile* pBTFile = oInfo.m_pFiles.GetNext( pos );
				if ( m_pFile.get() && m_pFile->GetName( nIndex ).empty() )
					m_pFile->SetName( nIndex, pBTFile->m_sPath.c_str() );
			}
		}
		else
			if ( m_pFile.get() && m_pFile->GetName( nIndex ).empty() )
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
		if ( m_pFile.get() == NULL || ! m_pFile->FromXML( pFile ) )
			return false;
	}
	else
	{
		CloseFile();
	}

	return true;
}
