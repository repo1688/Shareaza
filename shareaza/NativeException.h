#pragma once

//
// NativeException.h — 去 MFC 完成阶段：标准 C++ 异常类型
//
// 用 std::exception 派生的值异常替换原 MFC CException/CFileException 语义。
// 所有异常以值抛出、以 const 引用捕获，由编译器管理生命周期，不再需要 Delete()。
//

#include <exception>
#include <string>
#include <uv.h>

// 前置声明：CRazaFileException::ThrowOsError 内部调用
[[noreturn]] inline void RazaThrowFileException( int32_t nCause,
	int32_t lOsError = -1, const wchar_t* lpszFileName = nullptr );

// ---------------------------------------------------------------------------
// 异常基类：对应原 MFC CException 的通用异常（用户/内存异常）
// ---------------------------------------------------------------------------
class CRazaException : public std::exception
{
public:
	CRazaException() : m_sMessage( "Raza exception" ) {}
	explicit CRazaException( const char* pszMessage )
		: m_sMessage( pszMessage ? pszMessage : "Raza exception" ) {}

	const char* what() const noexcept override { return m_sMessage.c_str(); }

private:
	std::string m_sMessage;
};

// ---------------------------------------------------------------------------
// 文件异常：对应原 MFC CFileException
// ---------------------------------------------------------------------------
class CRazaFileException : public CRazaException
{
public:
	enum
	{
		none,
		genericException,
		fileNotFound,
		badPath,
		tooManyOpenFiles,
		accessDenied,
		invalidFile,
		removeCurrentDir,
		directoryFull,
		badSeek,
		hardIO,
		sharingViolation,
		lockViolation,
		diskFull,
		endOfFile
	};

	CRazaFileException( int32_t nCause = none, int32_t lOsError = -1,
		const wchar_t* lpszFileName = nullptr )
		: CRazaException( "File exception" )
		, m_cause( nCause )
		, m_lOsError( lOsError )
		, m_strFileName( lpszFileName ? lpszFileName : L"" )
	{
	}

	// Map the platform OS error through libuv into unified UV_* codes.
	static int32_t OsErrorToException( int32_t lOsErr )
	{
		switch ( -uv_translate_sys_error( static_cast<int>( lOsErr ) ) )
		{
		case 0:                    return none;
		case UV_ENOENT:            return fileNotFound;
		case UV_EACCES:
		case UV_EPERM:             return accessDenied;
		case UV_EMFILE:
		case UV_ENFILE:            return tooManyOpenFiles;
		case UV_EBADF:             return invalidFile;
		case UV_EINVAL:
		case UV_ENOTDIR:           return badPath;
		case UV_EEXIST:            return sharingViolation;
		case UV_EBUSY:             return lockViolation;
		case UV_ENOSPC:            return diskFull;
		case UV_EIO:
		case UV_ENODEV:            return hardIO;
		case UV_EISDIR:            return removeCurrentDir;
		case UV_EXDEV:             return badPath;
		case UV_EFBIG:             return diskFull;
		case UV_ESPIPE:            return badSeek;
		case UV_EPIPE:             return hardIO;
		default:                   return genericException;
		}
	}

	// 与 MFC CFileException::ThrowOsError 一致：lOsError==0 时不抛出
	static void ThrowOsError( int32_t lOsError, const wchar_t* lpszFileName = nullptr )
	{
		if ( lOsError != 0 )
			RazaThrowFileException( OsErrorToException( lOsError ), lOsError, lpszFileName );
	}

	int32_t         m_cause;
	int32_t            m_lOsError;
	std::wstring    m_strFileName;
};

// ---------------------------------------------------------------------------
// 抛出函数（值抛出，对应原 MFC AfxThrow*）
// ---------------------------------------------------------------------------
[[noreturn]] inline void RazaThrowUserException()
{
	throw CRazaException();
}

[[noreturn]] inline void RazaThrowMemoryException()
{
	throw CRazaException();
}

[[noreturn]] inline void RazaThrowFileException( int32_t nCause,
	int32_t lOsError, const wchar_t* lpszFileName )
{
	throw CRazaFileException( nCause, lOsError, lpszFileName );
}
