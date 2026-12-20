#pragma once

//
// ExceptionCompat.h — 去 MFC 阶段 6：自实现异常类型与抛出函数
//
// 替换 MFC 静态库(uafxcw)提供的 CException/CFileException/CArchiveException
// 以及 AfxThrowUserException/AfxThrowMemoryException/AfxThrowFileException/
// AfxThrowArchiveException。语义对齐 MFC（afx.h / filex.cpp / arccore.cpp）：
//   - 异常以指针形式抛出，调用方 catch 后显式 Delete()
//   - CRazaFileException 的 cause 枚举值与 MFC CFileException 完全一致，
//     OsErrorToException 的错误码映射逐条复制自 MFC filex.cpp
//   - CRazaArchiveException 的 cause 枚举值与 MFC CArchiveException 完全一致
//
// 由 StdAfx.h 在 StringCompat.h 之后包含（异常类内的 CString 已重定向到
// CRazaString），随后把 CException/CFileException/CArchiveException 重定向到
// 本文件类型。
//

#include <windows.h>
#include <tchar.h>

// 前置声明：CRazaFileException::ThrowOsError 内部调用
inline void __declspec(noreturn) RazaThrowFileException( int32_t nCause,
	LONG lOsError, LPCTSTR lpszFileName );


// ---------------------------------------------------------------------------
// 异常基类：与 MFC CException 的接口子集一致（Delete() 释放自身）
// ---------------------------------------------------------------------------
class CRazaException
{
public:
	virtual ~CRazaException() {}

	// MFC 异常都以指针抛出，由捕获方调用 Delete() 释放（等价于 delete this）
	virtual void Delete() { delete this; }
};


// ---------------------------------------------------------------------------
// 文件异常：对应 MFC CFileException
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

	explicit CRazaFileException( int32_t nCause = none, LONG lOsError = -1,
		LPCTSTR lpszFileName = NULL )
		: m_cause( nCause )
		, m_lOsError( lOsError )
		, m_strFileName( lpszFileName ? lpszFileName : _T("") )
	{
	}

	// 与 MFC CFileException::OsErrorToException 逐条一致（filex.cpp）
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
	static void ThrowOsError( LONG lOsError, LPCTSTR lpszFileName = NULL )
	{
		if ( lOsError != 0 )
			RazaThrowFileException( OsErrorToException( lOsError ), lOsError, lpszFileName );
	}

	int32_t     m_cause;
	LONG    m_lOsError;
	CString m_strFileName;
};


// ---------------------------------------------------------------------------
// 归档异常：对应 MFC CArchiveException
// ---------------------------------------------------------------------------
class CRazaArchiveException : public CRazaException
{
public:
	enum
	{
		none,
		genericException,
		readOnly,
		endOfFile,
		writeOnly,
		badIndex,
		badClass,
		badSchema,
		bufferFull
	};

	explicit CRazaArchiveException( int32_t nCause = none, LPCTSTR lpszArchiveName = NULL )
		: m_cause( nCause )
		, m_strFileName( lpszArchiveName ? lpszArchiveName : _T("") )
	{
	}

	int32_t     m_cause;
	CString m_strFileName;
};


// ---------------------------------------------------------------------------
// 抛出函数（对应 MFC AfxThrow*；本工程仅使用以下 4 个）
// ---------------------------------------------------------------------------
inline void __declspec(noreturn) RazaThrowUserException()
{
	throw new CRazaException();
}

inline void __declspec(noreturn) RazaThrowMemoryException()
{
	throw new CRazaException();
}

inline void __declspec(noreturn) RazaThrowFileException( int32_t nCause,
	LONG lOsError = -1, LPCTSTR lpszFileName = NULL )
{
	throw new CRazaFileException( nCause, lOsError, lpszFileName );
}

inline void __declspec(noreturn) RazaThrowArchiveException( int32_t nCause,
	LPCTSTR lpszArchiveName = NULL )
{
	throw new CRazaArchiveException( nCause, lpszArchiveName );
}
