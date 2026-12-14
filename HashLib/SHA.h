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
		uint32& operator[](size_t i) { return data[ i ]; }
		const uint32& operator[](size_t i) const { return data[ i ]; }
		uint32 data[ 5 ];
	};

	void GetHash(__in_bcount(20) uchar* pHash) const;

#ifndef HASHLIB_USE_ASM
	struct TransformArray
	{
		__forceinline TransformArray(const uint32* const buffer);
		__forceinline uint32 operator[](uint32 index) const
		{
			return m_buffer[ index ];
		}
		uint32 m_buffer[ 80 ];
	};
#endif

	struct SHA1State
	{
		static const size_t	blockSize = 64;
		uint64	m_nCount;
		uint32	m_nState[ 5 ];
		uchar	m_oBuffer[ blockSize ];
	};

private:
	SHA1State m_State;

#ifndef HASHLIB_USE_ASM
	__forceinline void Transform(const TransformArray w);
#endif
};
