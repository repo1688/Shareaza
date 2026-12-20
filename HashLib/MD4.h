#pragma once

class HASHLIB_API CMD4
{
public:
	CMD4();
	~CMD4() {}

	void Reset();
	void Add(const void* pData, size_t nLength);
	void Finish();
	
	struct HASHLIB_API Digest // 128 bit
	{
		uint32_t& operator[](size_t i) { return data[ i ]; }
		const uint32_t& operator[](size_t i) const { return data[ i ]; }
		uint32_t data[ 4 ];
	};

	void GetHash(__in_bcount(16) uint8_t* pHash) const;

	struct MD4State
	{
		static const size_t blockSize = 64;
		uint64_t	m_nCount;
		uint32_t	m_nState[ 4 ];
		uint8_t	m_oBuffer[ blockSize ];
	};

private:
	MD4State m_State;

#ifndef HASHLIB_USE_ASM
	__forceinline void Transform(const uint32_t* data);
#endif
};
