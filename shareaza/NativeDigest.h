#pragma once

// Native OpenSSL EVP digest primitives. MD4 is provided by OpenSSL's legacy
// provider (needed for ED2K hashsets); MD5 and SHA1 are in the default provider.
#include <openssl/evp.h>
#include <openssl/provider.h>
#include <cstring>
#include <cstddef>
#include <cstdint>

inline void RazaEnsureOpenSslLegacyProvider()
{
	static const bool s_bLoaded = []() -> bool
	{
		OSSL_PROVIDER_load( nullptr, "default" );
		return OSSL_PROVIDER_load( nullptr, "legacy" ) != nullptr;
	}();
	( void )s_bLoaded;
}

inline const EVP_MD* RazaMd4Digest()
{
	RazaEnsureOpenSslLegacyProvider();
	return EVP_md4();
}
inline const EVP_MD* RazaMd5Digest()
{
	return EVP_md5();
}
inline const EVP_MD* RazaSha1Digest()
{
	return EVP_sha1();
}

inline void RazaDigestBytes(const void* pData, size_t nLength, const EVP_MD* pMd, uint8_t* pOut)
{
	unsigned int nSize = 0;
	if ( EVP_Digest( pData, nLength, pOut, &nSize, pMd, nullptr ) != 1 )
		std::memset( pOut, 0, static_cast< size_t >( EVP_MD_get_size( pMd ) ) );
}

// Streaming wrapper over EVP_MD_CTX for incremental file hashing.
class RazaDigestStream
{
public:
	explicit RazaDigestStream(const EVP_MD* pMd)
		: m_pMd( pMd )
		, m_pCtx( EVP_MD_CTX_new() )
	{
		if ( m_pCtx ) EVP_DigestInit_ex( m_pCtx, m_pMd, nullptr );
	}
	~RazaDigestStream()
	{
		EVP_MD_CTX_free( m_pCtx );
	}
	RazaDigestStream(const RazaDigestStream& oOther)
		: m_pMd( oOther.m_pMd )
		, m_pCtx( oOther.m_pCtx ? EVP_MD_CTX_new() : nullptr )
	{
		if ( m_pCtx && oOther.m_pCtx ) EVP_MD_CTX_copy_ex( m_pCtx, oOther.m_pCtx );
	}
	RazaDigestStream& operator=(const RazaDigestStream& oOther)
	{
		if ( this != &oOther )
		{
			m_pMd = oOther.m_pMd;
			if ( oOther.m_pCtx )
			{
				if ( ! m_pCtx ) m_pCtx = EVP_MD_CTX_new();
				EVP_MD_CTX_copy_ex( m_pCtx, oOther.m_pCtx );
			}
			else
			{
				EVP_MD_CTX_free( m_pCtx );
				m_pCtx = nullptr;
			}
		}
		return *this;
	}

	void Reset()
	{
		if ( m_pCtx ) EVP_DigestInit_ex( m_pCtx, m_pMd, nullptr );
	}
	void Add(const void* pData, size_t nLength)
	{
		if ( m_pCtx && pData && nLength ) EVP_DigestUpdate( m_pCtx, pData, nLength );
	}
	void Finish(uint8_t* pOut)
	{
		unsigned int nSize = 0;
		if ( m_pCtx )
		{
			EVP_DigestFinal_ex( m_pCtx, pOut, &nSize );
			EVP_DigestInit_ex( m_pCtx, m_pMd, nullptr );
		}
		else
			std::memset( pOut, 0, static_cast< size_t >( EVP_MD_get_size( m_pMd ) ) );
	}

private:
	const EVP_MD* m_pMd;
	EVP_MD_CTX* m_pCtx;
};
