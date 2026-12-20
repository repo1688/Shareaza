#pragma once


namespace Fragments
{

inline void SerializeOut(CArchive& ar, const Ranges::Range< uint64 >& out)
{
	ar << out.begin() << out.size();
}

inline Ranges::Range< uint64 > SerializeIn(CArchive& ar, int32_t version)
{
	try
	{
		if ( version >= 29 )
		{
			uint64 begin, length;
			ar >> begin >> length;
			if ( begin + length < begin )
				RazaThrowArchiveException( CRazaArchiveException::genericException );

			return Ranges::Range< uint64 >( begin, begin + length );
		}
		else
		{
			uint32 begin, length;
			ar >> begin >> length;
			if ( begin + length < begin )
				RazaThrowArchiveException( CRazaArchiveException::genericException );

			return Ranges::Range< uint64 >( begin, begin + length );
		}
	}
	catch ( Exception& )
	{
		RazaThrowArchiveException( CRazaArchiveException::genericException );
	}
}

// used in FragmentedFile.cpp
inline void SerializeOut1(CArchive& ar,
	const Ranges::List< Ranges::Range< uint64 >, ListTraits >& out)
{
	uint64 nTotal = out.limit();
	uint64 nRemaining = out.length_sum();
	uint32 nFragments = static_cast< uint32 >( out.size() );
	ar << nTotal << nRemaining << nFragments;

	for ( Ranges::List< Ranges::Range< uint64 >, ListTraits >::const_iterator i = out.begin();
		i != out.end(); ++i )
	{
		SerializeOut( ar, *i );
	}
}

inline void SerializeIn1(CArchive& ar,
	Ranges::List< Ranges::Range< uint64 >, ListTraits >& in, int32_t version)
{
	if ( version >= 29 )
	{
		try
		{
			uint64 nTotal, nRemaining;
			uint32 nFragments;
			ar >> nTotal >> nRemaining >> nFragments;
			{
				Ranges::List< Ranges::Range< uint64 >, ListTraits > oNewRange( nTotal );
				in.swap( oNewRange );
			}
			for ( ; nFragments--; )
			{
				const Ranges::Range< uint64 >& fragment = SerializeIn( ar, version );
				if ( fragment.end() > nTotal )
					RazaThrowArchiveException( CRazaArchiveException::genericException );

				in.insert( in.end(), fragment );
			}
			// Sanity check
			if ( in.length_sum() != nRemaining )
				RazaThrowArchiveException( CRazaArchiveException::genericException );
		}
		catch ( Exception& )
		{
			RazaThrowArchiveException( CRazaArchiveException::genericException );
		}
	}
	else
	{
		try
		{
			uint32 nTotal, nRemaining;
			uint32 nFragments;
			ar >> nTotal >> nRemaining >> nFragments;
			{
				Ranges::List< Ranges::Range< uint64 >, ListTraits > oNewRange( nTotal );
				in.swap( oNewRange );
			}
			for ( ; nFragments--; )
			{
				const Ranges::Range< uint64 >& fragment = SerializeIn( ar, version );
				if ( fragment.end() > nTotal )
					RazaThrowArchiveException( CRazaArchiveException::genericException );

				in.insert( in.end(), fragment );
			}
			// Sanity check
			if ( in.length_sum() != nRemaining )
				RazaThrowArchiveException( CRazaArchiveException::genericException );
		}
		catch ( Exception& )
		{
			RazaThrowArchiveException( CRazaArchiveException::genericException );
		}
	}
}

// used in DownloadSource.cpp
inline void SerializeOut2(CArchive& ar,
	const Ranges::List< Ranges::Range< uint64 >, ListTraits >& out)
{
	ar.WriteCount( out.size() );

	for ( Ranges::List< Ranges::Range< uint64 >, ListTraits >::const_iterator i	= out.begin();
		i != out.end(); ++i )
	{
		SerializeOut( ar, *i );
	}
}

inline void SerializeIn2(CArchive& ar,
	Ranges::List< Ranges::Range< uint64 >, ListTraits >& in, int32_t version)
{
	try
	{
		if ( version >= 20 )
		{
			for ( DWORD_PTR count = ar.ReadCount(); count--; )
			{
				const Ranges::Range< uint64 >& fragment = SerializeIn( ar, version );
				if ( fragment.end() > in.limit() )
					RazaThrowArchiveException( CRazaArchiveException::genericException );
				in.insert( in.end(), fragment );
			}
		}
		else if ( version >= 5 )
		{
			while ( ar.ReadCount() )
			{
				const Ranges::Range< uint64 >& fragment = SerializeIn( ar, version );
				if ( fragment.end() > in.limit() )
					RazaThrowArchiveException( CRazaArchiveException::genericException );
				in.insert( in.end(), fragment );
			}
		}
	}
	catch ( Exception& )
	{
		RazaThrowArchiveException( CRazaArchiveException::genericException );
	}
}

} // namespace Fragments
