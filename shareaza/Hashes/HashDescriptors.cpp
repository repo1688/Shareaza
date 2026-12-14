//! \file       Hashes/HashDescriptors.cpp
//! \brief      Defines urn prefixes for all hash types.

#include "..\StdAfx.h"

namespace Hashes
{
	namespace Policies
	{
		const UrnString Sha1Descriptor::urns[ Sha1Descriptor::numUrns ] =
		{
			{ 32 +  9,  9, 9, L"urn:sha1:" },
			{ 32 +  5,  5, 5, L"sha1:" },
			{ 85,      13,13, L"urn:bitprint:" },
			{ 81,       9, 9, L"bitprint:" }
		};

		const UrnString TigerDescriptor::urns[ TigerDescriptor::numUrns ] =
		{
			{ 39 + 16, 16, 16, L"urn:tree:tiger/:" },
			{ 39 + 12, 12, 12, L"tree:tiger/:" },
			{ 39 + 46, 46, 13, L"urn:bitprint:" },
			{ 39 + 42, 42,  9, L"bitprint:" },
			{ 39 + 15, 15, 15, L"urn:tree:tiger:" },
			{ 39 + 11, 11, 11, L"tree:tiger:" },
			{ 39 + 11, 11, 11, L"urn:ttroot:" }
		};

		const UrnString Ed2kDescriptor::urns[ Ed2kDescriptor::numUrns ] =
		{
			{ 32 + 13, 13, 13, L"urn:ed2khash:" },
			{ 32 +  5,  5,  5, L"ed2k:" },
			{ 32 +  9,  9,  9, L"urn:ed2k:" },
			{ 32 +  9,  9,  9, L"ed2khash:" }
		};

		const UrnString Md5Descriptor::urns[ Md5Descriptor::numUrns ] =
		{
			{ 32 +  8,  8,  8, L"urn:md5:" },
			{ 32 +  4,  4,  4, L"md5:" }
		};

		const UrnString BthDescriptor::urns[ BthDescriptor::numUrns ] =
		{
			{ 32 +  9,  9, 9, L"urn:btih:" },
			{ 32 +  5,  5, 5, L"btih:" }
		};
	} // namespace Policies

} // namespace Hashes
