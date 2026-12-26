// CZLib makes it easier to use the zlib compression library
// http://shareazasecurity.be/wiki/index.php?title=Developers.Code.CZLib

#pragma once

class CZLib  
{
public:
	// Compress nInput bytes at pInput to a new returned buffer of size pnOutput
	// Note: After use free memory by delete[] function
	static std::unique_ptr< uint8_t[] > Compress(LPCVOID pInput, uint32_t nInput, uint32_t* pnOutput, uint32_t nSuggest = 0);

	// Compress nInput bytes at pInput to a new returned buffer of size pnOutput
	// Note: After use free memory by free() function
	static uint8_t* Compress2(LPCVOID pInput, uint32_t nInput, uint32_t* pnOutput, uint32_t nSuggest = 0);

	// Decompress nInput bytes at pInput to a new returned buffer of size pnOutput
	// Note: After use free memory by delete[] function
	static std::unique_ptr< uint8_t[] > Decompress(LPCVOID pInput, uint32_t nInput, uint32_t* pnOutput);

	// Decompress nInput bytes at pInput to a new returned buffer of size pnOutput
	// Note: After use free memory by free() function
	static uint8_t* Decompress2(LPCVOID pInput, uint32_t nInput, uint32_t* pnOutput);
};
