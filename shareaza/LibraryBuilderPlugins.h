#pragma once


class CLibraryBuilderPlugins
{
public:
	static bool	ExtractPluginMetadata(DWORD nIndex, const CString& strPath);

private:
	static HRESULT SafeProcess(ILibraryBuilderPlugin* pPlugin, BSTR szPath, ISXMLElement* pElement);
};
