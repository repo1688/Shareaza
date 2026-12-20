#pragma once


struct CRegistry
{
	static CString GetString(LPCTSTR pszSection, LPCTSTR pszName, LPCTSTR pszDefault = NULL, LPCTSTR pszSubKey = NULL, BOOL bIgnoreHKCU = FALSE);

	static uint32_t GetDword(LPCTSTR pszSection, LPCTSTR pszName, uint32_t dwDefault = 0, LPCTSTR pszSubKey = NULL);

	inline static bool GetBool(LPCTSTR pszSection, LPCTSTR pszName, bool bDefault = false, LPCTSTR pszSubKey = NULL)
	{
		return ( GetDword( pszSection, pszName, ( bDefault ? 1 : 0 ), pszSubKey ) != 0 );
	}

	inline static int32_t GetInt(LPCTSTR pszSection, LPCTSTR pszName, int32_t nDefault = 0, LPCTSTR pszSubKey = NULL)
	{
		return (int32_t)GetDword( pszSection, pszName, (uint32_t)nDefault, pszSubKey );
	}

	inline static double GetFloat(LPCTSTR pszSection, LPCTSTR pszName, double fDefault = 0.0f, LPCTSTR pszSubKey = NULL)
	{
		CString buf;
		buf.Format( _T("%lg"), fDefault );
		return _tstof( GetString( pszSection, pszName, buf, pszSubKey ) );
	}

	static BOOL	SetString(LPCTSTR pszSection, LPCTSTR pszName, LPCTSTR pszValue, LPCTSTR pszSubKey = NULL);

	static BOOL	SetDword(LPCTSTR pszSection, LPCTSTR pszName, uint32_t nValue, LPCTSTR pszSubKey = NULL);

	static BOOL	DeleteValue(LPCTSTR pszSection, LPCTSTR pszName, LPCTSTR pszSubKey = NULL);

	static void	GetValueNames(LPCTSTR pszSection, CListCompat<CString>& oNames, LPCTSTR pszSubKey = NULL);

	static void	BeginBatch();
	static void	EndBatch();
	static void	Flush();


	inline static BOOL SetBool(LPCTSTR pszSection, LPCTSTR pszName, bool bValue, LPCTSTR pszSubKey = NULL)
	{
		return SetDword( pszSection, pszName, ( bValue ? 1 : 0 ), pszSubKey );
	}

	inline static BOOL SetInt(LPCTSTR pszSection, LPCTSTR pszName, int32_t nValue, LPCTSTR pszSubKey = NULL)
	{
		return SetDword( pszSection, pszName, (uint32_t)nValue, pszSubKey );
	}

	inline static BOOL SetFloat(LPCTSTR pszSection, LPCTSTR pszName, double fValue, LPCTSTR pszSubKey = NULL)
	{
		CString buf;
		buf.Format( _T("%lg"), fValue );
		return SetString( pszSection, pszName, buf, pszSubKey );
	}
};
