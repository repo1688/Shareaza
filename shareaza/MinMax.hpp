//! \file       MinMax.hpp
//! \brief      Defines min und max template funtions.

#pragma once

#include <type_traits>

#undef min
#undef max

const bool SHAREAZA_RESTRICT_WP64 = true;
// allow min to return the smaller type if called with unsigned arguments ?
const bool SHAREAZA_ADVANCED_MIN_TEMPLATE = true;

namespace min_max_detail
{
	// 1-based selection of the Nth type from a parameter pack
	template<int N, typename... Ts> struct NthType;
	template<typename T, typename... Ts> struct NthType<1, T, Ts...> { typedef T type; };
	template<int N, typename T, typename... Ts> struct NthType<N, T, Ts...> : NthType<N - 1, Ts...> {};

	//! \brief	Helper template to remove __w64 qualifier from a type
	template<typename T> struct RemoveWarning64 { typedef T type; };
	template<> struct RemoveWarning64< int32_t >
	{
		typedef int32_t type;
	};
	template<> struct RemoveWarning64< const int32_t >
	{
		typedef const int32_t type;
	};
	template<> struct RemoveWarning64< volatile int32_t >
	{
		typedef volatile int32_t type;
	};
	template<> struct RemoveWarning64< const volatile int32_t >
	{
		typedef const volatile int32_t type;
	};

	//! \brief	Helper template which applies all cv qualifiers of two given
	//!         types to the first type.
	template<typename T, typename U>
	struct UniteCvQualifiers
	{
		typedef typename min_max_detail::NthType<(
			std::is_volatile< U >::value
				? std::is_const< U >::value
					? 4
					: 3
				: std::is_const< U >::value
					? 2
					: 1
			), typename RemoveWarning64< T >::type,
			typename RemoveWarning64< const T >::type,
			typename RemoveWarning64< volatile T >::type,
			typename RemoveWarning64< const volatile T >::type >::type type;
	};

	//! \brief	Computes the correct result type (if any) for min and max
	template<typename T, typename U, bool opt = false>
	struct MinMaxResult
	{
	private:
		typedef typename std::remove_const< T >::type T_;
		typedef typename std::remove_const< U >::type U_;
		struct VolatilesTypesAreNotAllowedForMinMaxFunctions {};
		struct CannotIntermixSignedAndUnsignedTypesInForMinMax {};
		struct ReturnTypeForMinMaxCannotBeDeduced {};
		static T_ makeT();
		static U_ makeU();

		template<bool>
		struct Result
		{
			char dummy;
		};

		template<>
		struct Result< true >
		{
			char dummy[ 2 ];
		};

		template<typename X>
		static Result< std::is_same< X, T_ >::value >
			testT(X);

		template<typename X>
		static Result< std::is_same< X, U_ >::value >
			testU(X);

		static const bool conditionalIsT =
			sizeof( testT( true ? makeT() : makeU() ).dummy ) > sizeof( char );
		static const bool conditionalIsU =
			sizeof( testU( true ? makeT() : makeU() ).dummy ) > sizeof( char );
	public:
		typedef typename min_max_detail::NthType<(
			std::is_volatile< T >::value || std::is_volatile< U >::value
				? 3
				:
			std::is_same< T_, U_ >::value
				? 1
				:
			std::is_integral< T_ >::value && std::is_integral< U_ >::value
				? std::is_same< T_, char >::value
											|| std::is_same< U_, char >::value
					? 4
					:
				std::numeric_limits< T_ >::is_signed
										== std::numeric_limits< U_ >::is_signed
					? conditionalIsT
						? std::numeric_limits< T_ >::is_signed || !opt
							? 1
							: 2
						:
					conditionalIsU
						? std::numeric_limits< T_ >::is_signed || !opt
							? 2
							: 1
						: 5
					: 4
				:
			std::is_floating_point< T_ >::value && std::is_floating_point< U_ >::value
					|| std::is_pointer< T_ >::value
							&& std::is_pointer< U_ >::value
				? conditionalIsT
					? 1
					:
				conditionalIsU
					? 2
					: 5
				: 5
			), T_, U_,
			VolatilesTypesAreNotAllowedForMinMaxFunctions,
			CannotIntermixSignedAndUnsignedTypesInForMinMax,
			ReturnTypeForMinMaxCannotBeDeduced
		>::type primary;
		typedef typename std::conditional<
			( !SHAREAZA_RESTRICT_WP64 && sizeof( primary ) < 8 ),
			primary, typename RemoveWarning64< primary >::type >::type type;
	};

	template<typename T, typename U, bool opt = false>
	struct MinMaxResultRef
	{
	private:
		typedef typename std::remove_const< T >::type T_;
		typedef typename std::remove_const< U >::type U_;
	public:
		typedef typename min_max_detail::NthType<(
			std::is_volatile< T >::value || std::is_volatile< U >::value
				? 1
				: std::is_same< T_, U_ >::value
					? 2
					: (std::is_base_of< T_, U_ >::value && !std::is_same< T_, U_ >::value)
						? 2
						: (std::is_base_of< U_, T_ >::value && !std::is_same< U_, T_ >::value)
							? 3
							: 1
				),
				typename MinMaxResult< T, U, opt >::type,
				typename UniteCvQualifiers< T, U >::type&,
				typename UniteCvQualifiers< U, T >::type&
			>::type type;
	};
} // namespace min_max_detail

template<typename T, typename U>
typename min_max_detail
	::MinMaxResultRef< T, U, SHAREAZA_ADVANCED_MIN_TEMPLATE >::type
inline min(T& lhs, U& rhs)
{
	typedef min_max_detail
		::MinMaxResultRef< T, U, SHAREAZA_ADVANCED_MIN_TEMPLATE >::type Result;
	if ( rhs < lhs )
		return Result( rhs );
	else
		return Result( lhs );
}

template<typename T, typename U, typename Pred>
typename min_max_detail
	::MinMaxResultRef< T, U, SHAREAZA_ADVANCED_MIN_TEMPLATE >::type
inline min(T& lhs, U& rhs, const Pred& f)
{
	typedef min_max_detail
		::MinMaxResultRef< T, U, SHAREAZA_ADVANCED_MIN_TEMPLATE >::type Result;
	if ( f( rhs, lhs ) )
		return Result( rhs );
	else
		return Result( lhs );
}

template<typename T, typename U>
typename min_max_detail
	::MinMaxResult< T, U, SHAREAZA_ADVANCED_MIN_TEMPLATE >::type
inline min(const T& lhs, U& rhs)
{
	typedef min_max_detail
		::MinMaxResult< T, U, SHAREAZA_ADVANCED_MIN_TEMPLATE >::type Result;
	if ( rhs < lhs )
		return Result( rhs );
	else
		return Result( lhs );
}

template<typename T, typename U, typename Pred>
typename min_max_detail
	::MinMaxResult< T, U, SHAREAZA_ADVANCED_MIN_TEMPLATE >::type
inline min(const T& lhs, U& rhs, const Pred& f)
{
	typedef min_max_detail
		::MinMaxResult< T, U, SHAREAZA_ADVANCED_MIN_TEMPLATE >::type Result;
	if ( f( rhs, lhs ) )
		return Result( rhs );
	else
		return Result( lhs );
}

template<typename T, typename U>
typename min_max_detail
	::MinMaxResult< T, U, SHAREAZA_ADVANCED_MIN_TEMPLATE >::type
inline min(T& lhs, const U& rhs)
{
	typedef min_max_detail
		::MinMaxResult< T, U, SHAREAZA_ADVANCED_MIN_TEMPLATE >::type Result;
	if ( rhs < lhs )
		return Result( rhs );
	else
		return Result( lhs );
}

template<typename T, typename U, typename Pred>
typename min_max_detail
	::MinMaxResult< T, U, SHAREAZA_ADVANCED_MIN_TEMPLATE >::type
inline min(T& lhs, const U& rhs, const Pred& f)
{
	typedef min_max_detail
		::MinMaxResult< T, U, SHAREAZA_ADVANCED_MIN_TEMPLATE >::type Result;
	if ( f( rhs, lhs ) )
		return Result( rhs );
	else
		return Result( lhs );
}

template<typename T, typename U>
typename min_max_detail
	::MinMaxResult< T, U, SHAREAZA_ADVANCED_MIN_TEMPLATE >::type
inline min(const T& lhs, const U& rhs)
{
	typedef min_max_detail
		::MinMaxResult< T, U, SHAREAZA_ADVANCED_MIN_TEMPLATE >::type Result;
	if ( rhs < lhs )
		return Result( rhs );
	else
		return Result( lhs );
}

template<typename T, typename U, typename Pred>
typename min_max_detail
	::MinMaxResult< T, U, SHAREAZA_ADVANCED_MIN_TEMPLATE >::type
inline min(const T& lhs, const U& rhs, const Pred& f)
{
	typedef min_max_detail
		::MinMaxResult< T, U, SHAREAZA_ADVANCED_MIN_TEMPLATE >::type Result;
	if ( f( rhs, lhs ) )
		return Result( rhs );
	else
		return Result( lhs );
}

template<typename T, typename U>
typename min_max_detail::MinMaxResultRef< T, U >::type
inline max(T& lhs, U& rhs)
{
	typedef min_max_detail::MinMaxResultRef< T, U >::type Result;
	if ( lhs < rhs )
		return Result( rhs );
	else
		return Result( lhs );
}

template<typename T, typename U, typename Pred>
typename min_max_detail::MinMaxResultRef< T, U >::type
inline max(T& lhs, U& rhs, const Pred& f)
{
	typedef min_max_detail::MinMaxResultRef< T, U >::type Result;
	if ( f( lhs, rhs ) )
		return Result( rhs );
	else
		return Result( lhs );
}

template<typename T, typename U>
typename min_max_detail::MinMaxResult< T, U >::type
inline max(const T& lhs, U& rhs)
{
	typedef min_max_detail::MinMaxResult< T, U >::type Result;
	if ( lhs < rhs )
		return Result( rhs );
	else
		return Result( lhs );
}

template<typename T, typename U, typename Pred>
typename min_max_detail::MinMaxResult< T, U >::type
inline max(const T& lhs, U& rhs, const Pred& f)
{
	typedef min_max_detail::MinMaxResult< T, U >::type Result;
	if ( f( lhs, rhs ) )
		return Result( rhs );
	else
		return Result( lhs );
}

template<typename T, typename U>
typename min_max_detail::MinMaxResult< T, U >::type
inline max(T& lhs, const U& rhs)
{
	typedef min_max_detail::MinMaxResult< T, U >::type Result;
	if ( lhs < rhs )
		return Result( rhs );
	else
		return Result( lhs );
}

template<typename T, typename U, typename Pred>
typename min_max_detail::MinMaxResult< T, U >::type
inline max(T& lhs, const U& rhs, const Pred& f)
{
	typedef min_max_detail::MinMaxResult< T, U >::type Result;
	if ( f( lhs, rhs ) )
		return Result( rhs );
	else
		return Result( lhs );
}

template<typename T, typename U>
typename min_max_detail::MinMaxResult< T, U >::type
inline max(const T& lhs, const U& rhs)
{
	typedef min_max_detail::MinMaxResult< T, U >::type Result;
	if ( lhs < rhs )
		return Result( rhs );
	else
		return Result( lhs );
}

template<typename T, typename U, typename Pred>
typename min_max_detail::MinMaxResult< T, U >::type
inline max(const T& lhs, const U& rhs, const Pred& f)
{
	typedef min_max_detail::MinMaxResult< T, U >::type Result;
	if ( f( lhs, rhs ) )
		return Result( rhs );
	else
		return Result( lhs );
}
