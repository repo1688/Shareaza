#pragma once

class CImageFile;

class CThumbCache
{
public:
	static void InitDatabase();
	static BOOL	Load(LPCTSTR pszPath, CImageFile* pImage);
	static void Delete(LPCTSTR pszPath);
	static BOOL	Store(LPCTSTR pszPath, CImageFile* pImage);
	static BOOL Cache(LPCTSTR pszPath, CImageFile* pImage = NULL, BOOL bLoadFromFile = TRUE);
};
