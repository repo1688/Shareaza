#pragma once

class CAntiVirus
{
public:
	// Enum available anti-viruses and output results to ComboBox
	static void Enum(CComboBox& wndAntiVirus);

	// Free ComboBox memory allocated by Enum() method
	static void Free(CComboBox& wndAntiVirus);

	// Get user selected anti-virus from ComboBox filled by Enum() method
	static void UpdateData(CComboBox& wndAntiVirus);

	// Scan file for viruses (TRUE - ok, FALSE - infected)
	static bool Scan(LPCTSTR szPath);
};

extern CAntiVirus AntiVirus;
