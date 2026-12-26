#pragma once

//
// NativeFile.h — 去 MFC 完成阶段：原生 Win32 文件封装
//
// 直接基于 CreateFile/ReadFile/WriteFile 实现，不依赖 MFC。
// 提供工程实际使用的 RAII 文件 API 子集。异常类型见 NativeException.h。
//

#include <windows.h>
#include <string>
#include <vector>
#include <algorithm>


// ---------------------------------------------------------------------------
// CRazaFile：原生文件封装（仅实现工程实际使用的 API 子集）
// ---------------------------------------------------------------------------
class CRazaFile
{
public:
	static const HANDLE hFileNull;
	enum OpenFlags {
		modeRead         = (int32_t)0x00000,
		modeWrite        = (int32_t)0x00001,
		modeReadWrite    = (int32_t)0x00002,
		shareCompat      = (int32_t)0x00000,
		shareExclusive   = (int32_t)0x00010,
		shareDenyWrite   = (int32_t)0x00020,
		shareDenyRead    = (int32_t)0x00030,
		shareDenyNone    = (int32_t)0x00040,
		modeNoInherit    = (int32_t)0x00080,
		typeUnicode      = (int32_t)0x00400,
		modeCreate       = (int32_t)0x01000,
		modeNoTruncate   = (int32_t)0x02000,
		typeText         = (int32_t)0x04000,
		typeBinary       = (int32_t)0x08000,
		osNoBuffer       = (int32_t)0x10000,
		osWriteThrough   = (int32_t)0x20000,
		osRandomAccess   = (int32_t)0x40000,
		osSequentialScan = (int32_t)0x80000,
	};
	enum SeekPosition { begin = FILE_BEGIN, current = FILE_CURRENT, end = FILE_END };

	CRazaFile() : m_hFile( INVALID_HANDLE_VALUE ), m_bCloseOnDelete( FALSE ) {}
	CRazaFile( const wchar_t* lpszFileName, UINT nOpenFlags )
		: m_hFile( INVALID_HANDLE_VALUE ), m_bCloseOnDelete( FALSE )
	{
		Open( lpszFileName, nOpenFlags );
	}
	virtual ~CRazaFile()
	{
		if ( m_bCloseOnDelete && m_hFile != INVALID_HANDLE_VALUE ) Close();
	}

	BOOL Open( const wchar_t* lpszFileName, UINT nOpenFlags )
	{
		if ( m_hFile != INVALID_HANDLE_VALUE ) Close();

		uint32_t dwAccess;
		switch ( nOpenFlags & 3 )
		{
		case modeRead:      dwAccess = GENERIC_READ; break;
		case modeWrite:     dwAccess = GENERIC_WRITE; break;
		case modeReadWrite: dwAccess = GENERIC_READ | GENERIC_WRITE; break;
		default:            dwAccess = GENERIC_READ; break;
		}

		uint32_t dwShare;
		switch ( nOpenFlags & 0x70 )
		{
		case shareDenyWrite: dwShare = FILE_SHARE_READ; break;
		case shareDenyRead:  dwShare = FILE_SHARE_WRITE; break;
		case shareDenyNone:  dwShare = FILE_SHARE_READ | FILE_SHARE_WRITE; break;
		default:             dwShare = 0; break;
		}

		uint32_t dwCreate;
		if ( nOpenFlags & modeCreate )
			dwCreate = ( nOpenFlags & modeNoTruncate ) ? OPEN_ALWAYS : CREATE_ALWAYS;
		else
			dwCreate = OPEN_EXISTING;

		uint32_t dwFlags = FILE_ATTRIBUTE_NORMAL;
		if ( nOpenFlags & osNoBuffer )       dwFlags |= FILE_FLAG_NO_BUFFERING;
		if ( nOpenFlags & osWriteThrough )   dwFlags |= FILE_FLAG_WRITE_THROUGH;
		if ( nOpenFlags & osRandomAccess )   dwFlags |= FILE_FLAG_RANDOM_ACCESS;
		if ( nOpenFlags & osSequentialScan ) dwFlags |= FILE_FLAG_SEQUENTIAL_SCAN;

		SECURITY_ATTRIBUTES sa = { sizeof( sa ), NULL,
			( nOpenFlags & modeNoInherit ) ? FALSE : TRUE };

		m_hFile = ::CreateFile( lpszFileName, dwAccess, dwShare, &sa,
			dwCreate, dwFlags, NULL );
		if ( m_hFile == INVALID_HANDLE_VALUE ) return FALSE;
		m_bCloseOnDelete = TRUE;
		return TRUE;
	}

	virtual void Close()
	{
		if ( m_hFile != INVALID_HANDLE_VALUE )
		{
			::CloseHandle( m_hFile );
			m_hFile = INVALID_HANDLE_VALUE;
		}
		m_bCloseOnDelete = FALSE;
	}

	// 丢弃缓冲并关闭；Win32 同步句柄下等价 Close()
	virtual void Abort() { Close(); }

	virtual UINT Read( void* lpBuf, UINT nCount )
	{
		if ( nCount == 0 || m_hFile == INVALID_HANDLE_VALUE ) return 0;
		uint32_t dwRead = 0;
		if ( ! ::ReadFile( m_hFile, lpBuf, nCount, (LPDWORD)&dwRead, NULL ) )
			RazaThrowFileException( ::GetLastError() );
		return (UINT)dwRead;
	}

	virtual void Write( const void* lpBuf, UINT nCount )
	{
		if ( nCount == 0 || m_hFile == INVALID_HANDLE_VALUE ) return;
		uint32_t dwWritten = 0;
		if ( ! ::WriteFile( m_hFile, lpBuf, nCount, (LPDWORD)&dwWritten, NULL ) ||
			dwWritten != nCount )
			RazaThrowFileException( ::GetLastError() );
	}

	virtual ULONGLONG Seek( LONGLONG lOff, UINT nFrom )
	{
		LARGE_INTEGER li;
		li.QuadPart = lOff;
		if ( ! ::SetFilePointerEx( m_hFile, li, &li, (uint32_t)nFrom ) )
			RazaThrowFileException( ::GetLastError() );
		return (ULONGLONG)li.QuadPart;
	}

	virtual ULONGLONG GetLength() const
	{
		LARGE_INTEGER li = {};
		if ( m_hFile != INVALID_HANDLE_VALUE )
			::GetFileSizeEx( m_hFile, &li );
		return (ULONGLONG)li.QuadPart;
	}

	virtual ULONGLONG GetPosition() const { return ((CRazaFile*)this)->Seek( 0, FILE_CURRENT ); }
	virtual void SeekToBegin() { Seek( 0, FILE_BEGIN ); }
	virtual void SeekToEnd()   { Seek( 0, FILE_END ); }

	virtual void Flush() { if ( m_hFile != INVALID_HANDLE_VALUE ) ::FlushFileBuffers( m_hFile ); }

	void SetLength( ULONGLONG dwNewLen )
	{
		LARGE_INTEGER li;
		li.QuadPart = dwNewLen;
		if ( ! ::SetFilePointerEx( m_hFile, li, NULL, FILE_BEGIN ) ||
			! ::SetEndOfFile( m_hFile ) )
			RazaThrowFileException( ::GetLastError() );
	}

	operator HANDLE() const throw() { return m_hFile; }

	HANDLE  m_hFile;
	BOOL    m_bCloseOnDelete;

private:
	CRazaFile( const CRazaFile& );
	CRazaFile& operator=( const CRazaFile& );

	static void RazaThrowFileException( uint32_t dwError )
	{
		CRazaFileException::ThrowOsError( (LONG)dwError );
	}
};

// ---------------------------------------------------------------------------
// CRazaStdioFile：文本行读取实现（ReadString 接受 std::wstring）
// ---------------------------------------------------------------------------
class CRazaStdioFile : public CRazaFile
{
public:
	// 逐字节读取一行，行尾 \r\n 按文本模式语义丢弃（\n 终止、\r 忽略）。
	// EOF 且未读到任何字符时返回 FALSE。
	BOOL ReadString( std::wstring& rString )
	{
		rString.clear();
		if ( m_hFile == INVALID_HANDLE_VALUE ) return FALSE;

		char ch;
		UINT nRead = 0;
		BOOL bAny = FALSE;
		while ( ( nRead = Read( &ch, 1 ) ) == 1 )
		{
			if ( ch == '\n' ) break;
			if ( ch == '\r' ) continue;
			bAny = TRUE;
			rString += (wchar_t)(uint8_t)ch;
		}
		return bAny || ( nRead == 1 && ch == '\n' );
	}
};

// ---------------------------------------------------------------------------
// CRazaMemFile：内存文件实现（DiscoveryServices 的 WebCache 导入用）
// ---------------------------------------------------------------------------
class CRazaMemFile : public CRazaFile
{
public:
	CRazaMemFile() : m_nPos( 0 ) {}

	virtual UINT Read( void* lpBuf, UINT nCount )
	{
		UINT nAvail = (UINT)m_oData.size() - m_nPos;
		UINT nRead = std::min( nCount, nAvail );
		if ( nRead ) memcpy( lpBuf, &m_oData[ m_nPos ], nRead );
		m_nPos += nRead;
		return nRead;
	}
	virtual void Write( const void* lpBuf, UINT nCount )
	{
		const uint8_t* p = (const uint8_t*)lpBuf;
		m_oData.insert( m_oData.end(), p, p + nCount );
	}
	virtual ULONGLONG Seek( LONGLONG lOff, UINT nFrom )
	{
		LONGLONG nBase = nFrom == FILE_BEGIN ? 0 :
			nFrom == FILE_END ? (LONGLONG)m_oData.size() : (LONGLONG)m_nPos;
		LONGLONG nNew = nBase + lOff;
		if ( nNew < 0 ) nNew = 0;
		m_nPos = (size_t)nNew;
		return (ULONGLONG)m_nPos;
	}
	virtual ULONGLONG GetLength() const { return (ULONGLONG)m_oData.size(); }
	virtual ULONGLONG GetPosition() const { return (ULONGLONG)m_nPos; }
	virtual void SeekToBegin() { m_nPos = 0; }
	virtual void SeekToEnd()   { m_nPos = m_oData.size(); }
	virtual void Flush() {}
	virtual void Close() {}
	virtual void Abort() {}

private:
	std::vector< uint8_t > m_oData;
	size_t              m_nPos;
};

// static 数据成员定义（头文件内，inline 变量语义由 selectany 保证单实例）
__declspec(selectany) const HANDLE CRazaFile::hFileNull = INVALID_HANDLE_VALUE;
