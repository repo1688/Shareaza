#pragma once

#include <vector>

struct CPreConnectItem
{
	std::wstring	m_sProtocol;	// "bt" or "ed2k"
	std::wstring	m_sHost;
	uint16_t		m_nPort;
};

struct CRegistry
{
	static void GetPreConnect(std::vector<CPreConnectItem>& oItems);

	static std::wstring GetString(const wchar_t* pszSection, const wchar_t* pszName, const wchar_t* pszDefault = nullptr, const wchar_t* pszSubKey = nullptr, bool bIgnoreHKCU = false);

	static uint32_t GetDword(const wchar_t* pszSection, const wchar_t* pszName, uint32_t dwDefault = 0, const wchar_t* pszSubKey = nullptr);

	inline static bool GetBool(const wchar_t* pszSection, const wchar_t* pszName, bool bDefault = false, const wchar_t* pszSubKey = nullptr)
	{
		return ( GetDword( pszSection, pszName, ( bDefault ? 1 : 0 ), pszSubKey ) != 0 );
	}

	inline static int32_t GetInt(const wchar_t* pszSection, const wchar_t* pszName, int32_t nDefault = 0, const wchar_t* pszSubKey = nullptr)
	{
		return (int32_t)GetDword( pszSection, pszName, (uint32_t)nDefault, pszSubKey );
	}

	inline static double GetFloat(const wchar_t* pszSection, const wchar_t* pszName, double fDefault = 0.0f, const wchar_t* pszSubKey = nullptr)
	{
		std::wstring buf;
		buf = std::format( L"{:g}",  fDefault  );
		return RazaStrToDouble( GetString( pszSection, pszName, buf.c_str(), pszSubKey ).c_str() );
	}

	static bool	SetString(const wchar_t* pszSection, const wchar_t* pszName, const wchar_t* pszValue, const wchar_t* pszSubKey = nullptr);

	static bool	SetDword(const wchar_t* pszSection, const wchar_t* pszName, uint32_t nValue, const wchar_t* pszSubKey = nullptr);

	static bool	DeleteValue(const wchar_t* pszSection, const wchar_t* pszName, const wchar_t* pszSubKey = nullptr);

	static void	GetValueNames(const wchar_t* pszSection, std::list<std::wstring>& oNames, const wchar_t* pszSubKey = nullptr);

	static void	BeginBatch();
	static void	EndBatch();
	static void	Flush();


	inline static bool SetBool(const wchar_t* pszSection, const wchar_t* pszName, bool bValue, const wchar_t* pszSubKey = nullptr)
	{
		return SetDword( pszSection, pszName, ( bValue ? 1 : 0 ), pszSubKey );
	}

	inline static bool SetInt(const wchar_t* pszSection, const wchar_t* pszName, int32_t nValue, const wchar_t* pszSubKey = nullptr)
	{
		return SetDword( pszSection, pszName, (uint32_t)nValue, pszSubKey );
	}

	inline static bool SetFloat(const wchar_t* pszSection, const wchar_t* pszName, double fValue, const wchar_t* pszSubKey = nullptr)
	{
		std::wstring buf;
		buf = std::format( L"{:g}",  fValue  );
		return SetString( pszSection, pszName, buf.c_str(), pszSubKey );
	}
};
