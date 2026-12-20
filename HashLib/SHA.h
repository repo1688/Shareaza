#pragma once

class HASHLIB_API CSHA
{
public:
	CSHA();
	~CSHA() {}

	void Reset();
	void Add(const void* pData, size_t nLength);
	void Finish();

	struct HASHLIB_API Digest // 160 bit
	{
		uint32_t& operator[](size_t i) { return data[ i ]; }
		const uint32_t& operator[](size_t i) const { return data[ i ]; }
		uint32_t data[ 5 ];
	};

	void GetHash(__in_bcount(20) uint8_t* pHash) const;

#ifndef HASHLIB_USE_ASM
	struct TransformArray
	{
		__forceinline TransformArray(const uint32_t* const buffer);
		__forceinline uint32_t operator[](uint32_t index) const
		{
			return m_buffer[ index ];
		}
		uint32_t m_buffer[ 80 ];
	};
#endif

	struct SHA1State
	{
		static const size_t	blockSize = 64;
		uint64_t	m_nCount;
		uint32_t	m_nState[ 5 ];
		uint8_t	m_oBuffer[ blockSize ];
	};

private:
	SHA1State m_State;

#ifndef HASHLIB_USE_ASM
	__forceinline void Transform(const TransformArray w);
#endif
};
