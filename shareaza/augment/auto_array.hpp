#ifndef AUGMENT_AUTO_ARRAY_HPP_INCLUDED
#define AUGMENT_AUTO_ARRAY_HPP_INCLUDED

namespace augment
{

// 确保 T 为完整类型后 delete[]，禁止删除不完整类型
template<typename T>
inline void checked_array_delete(T* p) noexcept
{
	static_assert( sizeof( T ) > 0, "checked_array_delete requires a complete type" );
	delete[] p;
}

template<typename T>
class auto_array
{
public:
	typedef T element_type;
private:
	struct auto_array_ref
	{
		explicit auto_array_ref(element_type** ref) throw()
			: ref_( ref )
		{}
		element_type* release() throw()
		{
			element_type* ptr = *ref_;
			*ref_ = NULL;
			return ptr;
		}
		element_type** ref_;
	};
public:
	explicit auto_array(element_type* ptr = NULL) throw()
		: ptr_( ptr )
	{}
	auto_array(auto_array& other) throw()
		: ptr_( other.release() )
	{}
	auto_array(auto_array_ref other) throw()
		: ptr_( other.release() )
	{}
	~auto_array() throw()
	{
		if ( get() != NULL )
			checked_array_delete( get() );
	};

	auto_array& operator=(auto_array& other) throw()
	{
		reset( other.release() );
		return *this;
	}
	auto_array& operator=(auto_array_ref other) throw()
	{
		reset( other.release() );
		return *this;
	}

	element_type* get() const  throw()
	{
		return ptr_;
	}
	element_type& operator[](std::size_t index) const  throw()
	{
		return get()[ index ];
	}
	element_type* release() throw()
	{
		element_type* ptr = get();
		ptr_ = NULL;
		return ptr;
	}
	void reset(element_type* ptr = NULL) throw()
	{
		if ( ptr != get() && get() != NULL )
			checked_array_delete( get() );
		ptr_ = ptr;
	}

	operator auto_array_ref() throw()
	{
		return auto_array_ref( &ptr_ );
	}
private:
	element_type* ptr_;
};

} // namespace augment

#endif // #ifndef AUGMENT_AUTO_ARRAY_HPP_INCLUDED
