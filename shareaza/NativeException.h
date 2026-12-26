#pragma once

//
// NativeException.h — 去 MFC 完成阶段：标准 C++ 异常类型
//
// 用 std::exception 派生的值异常替换原 MFC CException/CFileException 语义。
// 所有异常以值抛出、以 const 引用捕获，由编译器管理生命周期，不再需要 Delete()。
//

#include <exception>
#include <string>
#include <windows.h>

// 前置声明：CRazaFileException::ThrowOsError 内部调用
inline void __declspec(noreturn) RazaThrowFileException( int32_t nCause,
	LONG lOsError = -1, const wchar_t* lpszFileName = NULL );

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

	CRazaFileException( int32_t nCause = none, LONG lOsError = -1,
		const wchar_t* lpszFileName = NULL )
		: CRazaException( "File exception" )
		, m_cause( nCause )
		, m_lOsError( lOsError )
		, m_strFileName( lpszFileName ? lpszFileName : L"" )
	{
	}

	// 与原 MFC CFileException::OsErrorToException 逐条一致（filex.cpp）
	static int32_t OsErrorToException( LONG lOsErr )
	{
		switch ( (UINT)lOsErr )
		{
		case NO_ERROR:                    return none;
		case ERROR_FILE_NOT_FOUND:        return fileNotFound;
		case ERROR_PATH_NOT_FOUND:        return badPath;
		case ERROR_TOO_MANY_OPEN_FILES:   return tooManyOpenFiles;
		case ERROR_ACCESS_DENIED:         return accessDenied;
		case ERROR_INVALID_HANDLE:        return fileNotFound;
		case ERROR_BAD_FORMAT:            return invalidFile;
		case ERROR_INVALID_ACCESS:        return accessDenied;
		case ERROR_INVALID_DRIVE:         return badPath;
		case ERROR_CURRENT_DIRECTORY:     return removeCurrentDir;
		case ERROR_NOT_SAME_DEVICE:       return badPath;
		case ERROR_NO_MORE_FILES:         return fileNotFound;
		case ERROR_WRITE_PROTECT:         return accessDenied;
		case ERROR_BAD_UNIT:              return hardIO;
		case ERROR_NOT_READY:             return hardIO;
		case ERROR_BAD_COMMAND:           return hardIO;
		case ERROR_CRC:                   return hardIO;
		case ERROR_BAD_LENGTH:            return badSeek;
		case ERROR_SEEK:                  return badSeek;
		case ERROR_NOT_DOS_DISK:          return invalidFile;
		case ERROR_SECTOR_NOT_FOUND:      return badSeek;
		case ERROR_WRITE_FAULT:           return accessDenied;
		case ERROR_READ_FAULT:            return badSeek;
		case ERROR_SHARING_VIOLATION:     return sharingViolation;
		case ERROR_LOCK_VIOLATION:        return lockViolation;
		case ERROR_WRONG_DISK:            return badPath;
		case ERROR_SHARING_BUFFER_EXCEEDED: return tooManyOpenFiles;
		case ERROR_HANDLE_EOF:            return endOfFile;
		case ERROR_HANDLE_DISK_FULL:      return diskFull;
		case ERROR_BAD_NETPATH:           return badPath;
		case ERROR_NETWORK_BUSY:          return accessDenied;
		case ERROR_DEV_NOT_EXIST:         return badPath;
		case ERROR_UNEXP_NET_ERR:         return hardIO;
		case ERROR_NETNAME_DELETED:       return accessDenied;
		case ERROR_NETWORK_ACCESS_DENIED: return accessDenied;
		default:                          return genericException;
		}
	}

	// 与 MFC CFileException::ThrowOsError 一致：lOsError==0 时不抛出
	static void ThrowOsError( LONG lOsError, const wchar_t* lpszFileName = NULL )
	{
		if ( lOsError != 0 )
			RazaThrowFileException( OsErrorToException( lOsError ), lOsError, lpszFileName );
	}

	int32_t         m_cause;
	LONG            m_lOsError;
	std::wstring    m_strFileName;
};

// ---------------------------------------------------------------------------
// 抛出函数（值抛出，对应原 MFC AfxThrow*）
// ---------------------------------------------------------------------------
inline void __declspec(noreturn) RazaThrowUserException()
{
	throw CRazaException();
}

inline void __declspec(noreturn) RazaThrowMemoryException()
{
	throw CRazaException();
}

inline void __declspec(noreturn) RazaThrowFileException( int32_t nCause,
	LONG lOsError, const wchar_t* lpszFileName )
{
	throw CRazaFileException( nCause, lOsError, lpszFileName );
}
