// CZLib makes it easier to use the zlib compression library
// http://shareazasecurity.be/wiki/index.php?title=Developers.Code.CZLib

#pragma once

class CZLib  
{
public:
	// Compress nInput bytes at pInput to a new returned buffer of size pnOutput
	// Note: After use free memory by delete[] function
	static auto_array< BYTE > Compress(LPCVOID pInput, DWORD nInput, DWORD* pnOutput, DWORD nSuggest = 0);

	// Compress nInput bytes at pInput to a new returned buffer of size pnOutput
	// Note: After use free memory by free() function
	static BYTE* Compress2(LPCVOID pInput, DWORD nInput, DWORD* pnOutput, DWORD nSuggest = 0);

	// Decompress nInput bytes at pInput to a new returned buffer of size pnOutput
	// Note: After use free memory by delete[] function
	static auto_array< BYTE > Decompress(LPCVOID pInput, DWORD nInput, DWORD* pnOutput);

	// Decompress nInput bytes at pInput to a new returned buffer of size pnOutput
	// Note: After use free memory by free() function
	static BYTE* Decompress2(LPCVOID pInput, DWORD nInput, DWORD* pnOutput);
};
