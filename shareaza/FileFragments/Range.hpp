#ifndef FILEFRAGMENTS_RANGE_HPP_INCLUDED
#define FILEFRAGMENTS_RANGE_HPP_INCLUDED

namespace Ranges
{

template< typename SizeT >
class Range
{
public:
	typedef SizeT size_type;
	Range(size_type begin, size_type end)
	: m_begin( begin ), m_end( end )
	{
		if ( end < begin )
		{
			m_begin = ~0ULL - 1000;
			m_end = ~0ULL;
			std::wstring msg;
			msg = std::format( L"RangeError - begin: {} - end: {}", begin, end );
			wprintf( L"%s\n", msg.c_str() );
		}
	}

	size_type begin() const { return m_begin; }
	size_type end() const { return m_end; }
	size_type size() const { return end() - begin(); }

private:
	size_type m_begin;
	size_type m_end;
};

template< typename SizeT >
bool operator==(const Range< SizeT >& lhs, const Range< SizeT >& rhs)
{
	return lhs.begin() == rhs.begin() && lhs.end() == rhs.end();
}

template< typename SizeT >
bool operator!=(const Range< SizeT >& lhs, const Range< SizeT >& rhs)
{
	return !( lhs == rhs );
}

template< typename SizeT >
struct RangeCompare
{
	bool operator()(const Range< SizeT >& lhs, const Range< SizeT >& rhs) const
	{
		return lhs.end() <= rhs.begin();
	}
};

} // namespace Ranges

#endif // FILEFRAGMENTS_RANGE_HPP_INCLUDED
