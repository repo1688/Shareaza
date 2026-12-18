#pragma once

//
// ArchiveCompat.h — 去 MFC 阶段 4：自实现归档层与文件包装
//
// 目标：在不改变上层 Serialize(CArchive&) 调用形态的前提下，彻底替换 MFC 的
//       CArchive / CFile，并逐字节复刻 MFC CArchive 的落盘格式（见
//       docs/archive-baseline.md）。本文件由 StdAfx.h 在 MFC 头之后包含，
//       随后通过宏把 CArchive/CFile 重定向到这里的实现。
//
// 字节格式基准（VS2026 14.52 / afx.inl + arccore.cpp）：
//   - 标量按本机小端原样写入（BYTE=1, WORD=2, LONG/DWORD/int=4,
//     LONGLONG/ULONGLONG=8, float=4, double=8）
//   - bool → BYTE(0/1)；wchar_t → WORD；int/unsigned → LONG；short → WORD
//   - CString(Unicode) → FF FF FE(WORD) + 长度编码 + UTF-16LE 字符数据（无 NUL）
//     长度编码：n<255 → 1 字节；n<0xFFFE → FF + WORD；
//               n<0xFFFFFFFF → FF + FFFF + DWORD；更大 → FF+FFFF+FFFFFFFF+QWORD
//   - WriteCount(n)：n<0xFFFF → WORD；否则 FFFF + DWORD（_WIN64 下
//     >=0xFFFFFFFF 再追加 QWORD）
//   - CTime → ULONGLONG(__time64_t)
//

#include <windows.h>
#include <tchar.h>


// ---------------------------------------------------------------------------
// RazaFile：CFile 的 Win32 实现（仅实现工程实际使用的 API 子集）
// ---------------------------------------------------------------------------
class CRazaFile
{
public:
	static const HANDLE hFileNull;
	enum OpenFlags {
		modeRead         = (int)0x00000,
		modeWrite        = (int)0x00001,
		modeReadWrite    = (int)0x00002,
		shareCompat      = (int)0x00000,
		shareExclusive   = (int)0x00010,
		shareDenyWrite   = (int)0x00020,
		shareDenyRead    = (int)0x00030,
		shareDenyNone    = (int)0x00040,
		modeNoInherit    = (int)0x00080,
		typeUnicode      = (int)0x00400,
		modeCreate       = (int)0x01000,
		modeNoTruncate   = (int)0x02000,
		typeText         = (int)0x04000,
		typeBinary       = (int)0x08000,
		osNoBuffer       = (int)0x10000,
		osWriteThrough   = (int)0x20000,
		osRandomAccess   = (int)0x40000,
		osSequentialScan = (int)0x80000,
	};
	enum SeekPosition { begin = FILE_BEGIN, current = FILE_CURRENT, end = FILE_END };

	CRazaFile() : m_hFile( INVALID_HANDLE_VALUE ), m_bCloseOnDelete( FALSE ) {}
	CRazaFile( LPCTSTR lpszFileName, UINT nOpenFlags )
		: m_hFile( INVALID_HANDLE_VALUE ), m_bCloseOnDelete( FALSE )
	{
		Open( lpszFileName, nOpenFlags );
	}
	virtual ~CRazaFile()
	{
		if ( m_bCloseOnDelete && m_hFile != INVALID_HANDLE_VALUE ) Close();
	}

	BOOL Open( LPCTSTR lpszFileName, UINT nOpenFlags )
	{
		if ( m_hFile != INVALID_HANDLE_VALUE ) Close();

		DWORD dwAccess;
		switch ( nOpenFlags & 3 )
		{
		case modeRead:      dwAccess = GENERIC_READ; break;
		case modeWrite:     dwAccess = GENERIC_WRITE; break;
		case modeReadWrite: dwAccess = GENERIC_READ | GENERIC_WRITE; break;
		default:            dwAccess = GENERIC_READ; break;
		}

		DWORD dwShare;
		switch ( nOpenFlags & 0x70 )
		{
		case shareDenyWrite: dwShare = FILE_SHARE_READ; break;
		case shareDenyRead:  dwShare = FILE_SHARE_WRITE; break;
		case shareDenyNone:  dwShare = FILE_SHARE_READ | FILE_SHARE_WRITE; break;
		default:             dwShare = 0; break;
		}

		DWORD dwCreate;
		if ( nOpenFlags & modeCreate )
			dwCreate = ( nOpenFlags & modeNoTruncate ) ? OPEN_ALWAYS : CREATE_ALWAYS;
		else
			dwCreate = OPEN_EXISTING;

		DWORD dwFlags = FILE_ATTRIBUTE_NORMAL;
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

	// MFC CFile::Abort() 只丢弃缓冲并关闭，Win32 同步句柄下等价 Close()
	virtual void Abort() { Close(); }

	virtual UINT Read( void* lpBuf, UINT nCount )
	{
		if ( nCount == 0 || m_hFile == INVALID_HANDLE_VALUE ) return 0;
		DWORD dwRead = 0;
		if ( ! ::ReadFile( m_hFile, lpBuf, nCount, &dwRead, NULL ) )
			RazaThrowFileException( ::GetLastError() );
		return (UINT)dwRead;
	}

	virtual void Write( const void* lpBuf, UINT nCount )
	{
		if ( nCount == 0 || m_hFile == INVALID_HANDLE_VALUE ) return;
		DWORD dwWritten = 0;
		if ( ! ::WriteFile( m_hFile, lpBuf, nCount, &dwWritten, NULL ) ||
			dwWritten != nCount )
			RazaThrowFileException( ::GetLastError() );
	}

	virtual ULONGLONG Seek( LONGLONG lOff, UINT nFrom )
	{
		LARGE_INTEGER li;
		li.QuadPart = lOff;
		if ( ! ::SetFilePointerEx( m_hFile, li, &li, (DWORD)nFrom ) )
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

	BOOL GetStatus( CFileStatus& rStatus ) const
	{
		BY_HANDLE_FILE_INFORMATION info;
		if ( m_hFile == INVALID_HANDLE_VALUE ||
			! ::GetFileInformationByHandle( m_hFile, &info ) ) return FALSE;
		rStatus.m_size = (LONGLONG)( ( (ULONGLONG)info.nFileSizeHigh << 32 ) | info.nFileSizeLow );
		FILETIME ft;
		::FileTimeToLocalFileTime( &info.ftCreationTime, &ft );
		rStatus.m_ctime = CTime( ft );
		::FileTimeToLocalFileTime( &info.ftLastWriteTime, &ft );
		rStatus.m_mtime = CTime( ft );
		rStatus.m_attribute = 0;
		return TRUE;
	}

	operator HANDLE() const throw() { return m_hFile; }

	HANDLE  m_hFile;
	BOOL    m_bCloseOnDelete;

private:
	CRazaFile( const CRazaFile& );
	CRazaFile& operator=( const CRazaFile& );

	static void RazaThrowFileException( DWORD dwError )
	{
		// 保留 MFC 异常类型，使调用方的 catch(CException*) 继续工作；
		// 异常宏本身属去 MFC 的独立后续阶段。
		CFileException::ThrowOsError( (LONG)dwError );
	}
};

// ---------------------------------------------------------------------------
// CRazaStdioFile：CStdioFile 的 Win32 文本行读取实现
// 只实现工程用到的 ReadString(CString&)。StdAfx.h 在包含本文件前已把 CString
// 重定向到自实现类型，因此这里的 CString 即 CRazaString，不引用 MFC 字符串。
// ---------------------------------------------------------------------------
class CRazaStdioFile : public CRazaFile
{
public:
	// 逐字节读取一行，行尾 \r\n 按 MFC 文本模式语义丢弃（\n 终止、\r 忽略）。
	// EOF 且未读到任何字符时返回 FALSE，与 MFC CStdioFile::ReadString 一致。
	BOOL ReadString( CString& rString )
	{
		rString.Empty();
		if ( m_hFile == INVALID_HANDLE_VALUE ) return FALSE;

		char ch;
		UINT nRead = 0;
		BOOL bAny = FALSE;
		while ( ( nRead = Read( &ch, 1 ) ) == 1 )
		{
			if ( ch == '\n' ) break;
			if ( ch == '\r' ) continue;
			bAny = TRUE;
			rString += (TCHAR)(unsigned char)ch;
		}
		return bAny || ( nRead == 1 && ch == '\n' );
	}
};

// ---------------------------------------------------------------------------
// CRazaMemFile：CMemFile 的内存文件实现（DiscoveryServices 的 WebCache 导入用）
// ---------------------------------------------------------------------------
class CRazaMemFile : public CRazaFile
{
public:
	CRazaMemFile() : m_nPos( 0 ) {}

	virtual UINT Read( void* lpBuf, UINT nCount )
	{
		UINT nAvail = (UINT)m_oData.size() - m_nPos;
		UINT nRead = min( nCount, nAvail );
		if ( nRead ) memcpy( lpBuf, &m_oData[ m_nPos ], nRead );
		m_nPos += nRead;
		return nRead;
	}
	virtual void Write( const void* lpBuf, UINT nCount )
	{
		const BYTE* p = (const BYTE*)lpBuf;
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
	std::vector< BYTE > m_oData;
	size_t              m_nPos;
};

// ---------------------------------------------------------------------------
// RazaArchive：CArchive 的逐字节兼容实现
// ---------------------------------------------------------------------------
class CRazaArchive
{
public:
	// 与 MFC CArchive::Mode 完全一致（store=0, load=1）
	enum Mode { store = 0, load = 1, bNoFlushOnDelete = 2, bNoByteSwap = 4 };

	CRazaArchive()
		: m_pFile( NULL ), m_nMode( store ), m_nBufSize( 0 )
	{}
	CRazaArchive( CRazaFile* pFile, INT nMode, UINT nBufSize = 4096 )
		: m_pFile( pFile ), m_nMode( nMode ), m_nBufSize( nBufSize )
	{}
	~CRazaArchive() {}

	BOOL IsStoring() const { return m_nMode == store; }
	BOOL IsLoading() const { return m_nMode == load; }
	CRazaFile* GetFile() const { return m_pFile; }
	void Flush() {}
	BOOL IsBufferEmpty() const { return TRUE; }

	void Close()
	{
		if ( m_pFile && IsStoring() ) m_pFile->Flush();
		m_pFile = NULL;
	}
	void Abort() { m_pFile = NULL; }

	UINT Read( void* lpBuf, UINT nMax )
	{
		RequireLoading();
		UINT nRead = m_pFile->Read( lpBuf, nMax );
		// MFC CArchive::Read 允许短读（返回实际字节数），只有标量 operator>> 在
		// FillBuffer 不足时才抛 endOfFile；这里保持一致。
		return nRead;
	}
	void Write( const void* lpBuf, UINT nMax )
	{
		RequireStoring();
		if ( nMax ) m_pFile->Write( lpBuf, nMax );
	}

	void WriteCount( DWORD_PTR dwCount )
	{
		if ( dwCount < 0xFFFF )
			*this << (WORD)dwCount;
		else
		{
			*this << (WORD)0xFFFF;
			if ( dwCount < 0xFFFFFFFF )
				*this << (DWORD)dwCount;
			else
			{
				*this << (DWORD)0xFFFFFFFF;
				*this << (ULONGLONG)dwCount;
			}
		}
	}
	DWORD_PTR ReadCount()
	{
		WORD w = 0;
		*this >> w;
		if ( w != 0xFFFF ) return w;
		DWORD dw = 0;
		*this >> dw;
		if ( dw != 0xFFFFFFFF ) return dw;
		ULONGLONG qw = 0;
		*this >> qw;
		return (DWORD_PTR)qw;
	}

	// ---- 标量：与 MFC afx.inl 完全一致的字节宽度 ----
	CRazaArchive& operator<<( BYTE by )         { Raw( by ); return *this; }
	CRazaArchive& operator<<( WORD w )          { Raw( w ); return *this; }
	CRazaArchive& operator<<( LONG l )          { Raw( l ); return *this; }
	CRazaArchive& operator<<( DWORD dw )        { Raw( dw ); return *this; }
	CRazaArchive& operator<<( LONGLONG qw )     { Raw( qw ); return *this; }
	CRazaArchive& operator<<( ULONGLONG qw )    { Raw( qw ); return *this; }
	CRazaArchive& operator<<( float f )         { Raw( f ); return *this; }
	CRazaArchive& operator<<( double d )        { Raw( d ); return *this; }
	CRazaArchive& operator<<( int i )           { return *this << (LONG)i; }
	CRazaArchive& operator<<( unsigned u )      { return *this << (LONG)u; }
	CRazaArchive& operator<<( short w )         { return *this << (WORD)w; }
	CRazaArchive& operator<<( char ch )         { return *this << (BYTE)ch; }
	CRazaArchive& operator<<( wchar_t ch )      { return *this << (WORD)ch; }
	CRazaArchive& operator<<( bool b )          { return *this << (BYTE)( b ? 1 : 0 ); }

	CRazaArchive& operator>>( BYTE& by )        { Raw( by ); return *this; }
	CRazaArchive& operator>>( WORD& w )         { Raw( w ); return *this; }
	CRazaArchive& operator>>( LONG& l )         { Raw( l ); return *this; }
	CRazaArchive& operator>>( DWORD& dw )       { Raw( dw ); return *this; }
	CRazaArchive& operator>>( LONGLONG& qw )    { Raw( qw ); return *this; }
	CRazaArchive& operator>>( ULONGLONG& qw )   { Raw( qw ); return *this; }
	CRazaArchive& operator>>( float& f )        { Raw( f ); return *this; }
	CRazaArchive& operator>>( double& d )       { Raw( d ); return *this; }
	CRazaArchive& operator>>( int& i )          { return *this >> (LONG&)i; }
	CRazaArchive& operator>>( unsigned& u )     { return *this >> (LONG&)u; }
	CRazaArchive& operator>>( short& w )        { return *this >> (WORD&)w; }
	CRazaArchive& operator>>( char& ch )        { return *this >> (BYTE&)ch; }
	CRazaArchive& operator>>( wchar_t& ch )     { return *this >> (WORD&)ch; }
	CRazaArchive& operator>>( bool& b )         { BYTE by = 0; *this >> by; b = ( by != 0 ); return *this; }

	// ---- CString（Unicode）：复刻 AfxWriteStringLength/AfxReadStringLength ----
	CRazaArchive& operator<<( const CString& str )
	{
		RequireStoring();
		WriteStringLength( (UINT_PTR)str.GetLength(), TRUE );
		Write( (LPCWSTR)str, (UINT)str.GetLength() * sizeof( wchar_t ) );
		return *this;
	}
	CRazaArchive& operator>>( CString& str )
	{
		RequireLoading();
		int nCharSize = sizeof( wchar_t );
		UINT_PTR nLength = ReadStringLength( nCharSize );
		ATL::CTempBuffer< wchar_t > buf( (UINT)nLength );
		UINT nBytes = nCharSize == sizeof( wchar_t )
			? (UINT)nLength * sizeof( wchar_t ) : (UINT)nLength;
		if ( Read( buf, nBytes ) != nBytes ) ThrowArchive( CArchiveException::endOfFile );
		str = CString( (LPCWSTR)buf, (int)nLength );
		return *this;
	}

	// ---- CTime：MFC 以 __time64_t (8 字节) 落盘 ----
	CRazaArchive& operator<<( const CTime& t )
	{
		__time64_t tt = t.GetTime();
		return *this << (ULONGLONG)tt;
	}
	CRazaArchive& operator>>( CTime& t )
	{
		ULONGLONG tt = 0;
		*this >> tt;
		t = CTime( (__time64_t)tt );
		return *this;
	}

private:
	CRazaFile* m_pFile;
	INT        m_nMode;
	UINT       m_nBufSize;

	void RequireStoring() const
	{
		if ( ! IsStoring() ) ThrowArchive( CArchiveException::readOnly );
	}
	void RequireLoading() const
	{
		if ( ! IsLoading() ) ThrowArchive( CArchiveException::writeOnly );
	}
	static void ThrowArchive( int nCause )
	{
		AfxThrowArchiveException( nCause );
	}

	template< class T >
	void Raw( T& value )
	{
		if ( IsStoring() )
			m_pFile->Write( &value, sizeof( T ) );
		else if ( m_pFile->Read( &value, sizeof( T ) ) != sizeof( T ) )
			ThrowArchive( CArchiveException::endOfFile );
	}

	void WriteStringLength( UINT_PTR nLength, BOOL bUnicode )
	{
		if ( bUnicode )
		{
			*this << (BYTE)0xFF;
			*this << (WORD)0xFFFE;
		}
		if ( nLength < 255 )                 *this << (BYTE)nLength;
		else if ( nLength < 0xFFFE )         { *this << (BYTE)0xFF; *this << (WORD)nLength; }
		else if ( nLength < 0xFFFFFFFFull )  { *this << (BYTE)0xFF; *this << (WORD)0xFFFF; *this << (DWORD)nLength; }
		else                                 { *this << (BYTE)0xFF; *this << (WORD)0xFFFF; *this << (DWORD)0xFFFFFFFF; *this << (ULONGLONG)nLength; }
	}

	UINT_PTR ReadStringLength( int& nCharSize )
	{
		nCharSize = sizeof( char );
		BYTE b = 0;
		*this >> b;
		if ( b < 0xFF ) return b;

		WORD w = 0;
		*this >> w;
		if ( w == 0xFFFE )
		{
			nCharSize = sizeof( wchar_t );
			*this >> b;
			if ( b < 0xFF ) return b;
			*this >> w;
		}
		if ( w < 0xFFFF ) return w;

		DWORD dw = 0;
		*this >> dw;
		if ( dw != 0xFFFFFFFF ) return dw;

		ULONGLONG qw = 0;
		*this >> qw;
		return (UINT_PTR)qw;
	}
};

// static 数据成员定义（头文件内，inline 变量语义由 selectany 保证单实例）
__declspec(selectany) const HANDLE CRazaFile::hFileNull = INVALID_HANDLE_VALUE;
