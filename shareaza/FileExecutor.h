#pragma once


class CFileExecutor
{
public:
	// Is file extension safe to execute?
	// Returns: TRI_TRUE - safe, TRI_FALSE - dangerous, TRI_UNKNOWN - cancel operation
	static TRISTATE IsSafeExecute(LPCTSTR szExt, LPCTSTR szFile = NULL);
	// Is file verified?
	// Returns: TRI_TRUE - secure, TRI_FALSE - insecure, TRI_UNKNOWN - cancel operation
	static TRISTATE	IsVerified(LPCTSTR szFile);
	// Execute one file
	static BOOL		Execute(LPCTSTR pszFile, LPCTSTR pszExt = NULL);
	// Execute file list
	static BOOL		Execute(const CStringList& pList);
	// Enqueue one file
	static BOOL		Enqueue(LPCTSTR pszFile, LPCTSTR pszExt = NULL);
	// Enqueue file list
	static BOOL		Enqueue(const CStringList& pList);

	static BOOL		DisplayURL(LPCTSTR pszURL);

protected:
	// Is file a video, audio or image file?
	static void DetectFileType(LPCTSTR pszFile, LPCTSTR szType, bool& bVideo, bool& bAudio, bool& bImage);

	// Extracts player form settings
	static CString GetCustomPlayer();
};
