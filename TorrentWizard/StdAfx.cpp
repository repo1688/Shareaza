#include "StdAfx.h"

// Disable exceptions if the memory allocation fails

class NoThrowNew
{
public:
	NoThrowNew() throw()
	{
		std::set_new_handler( &NoThrowNew::OutOfMemoryHandlerStd );
		_set_new_handler( &NoThrowNew::OutOfMemoryHandler );
		AfxSetNewHandler( &NoThrowNew::OutOfMemoryHandlerAfx );
	}

private:
	static void __cdecl OutOfMemoryHandlerStd() throw()
	{
	}

	static int32_t __cdecl OutOfMemoryHandler(size_t /* nSize */) throw()
	{
		return 0;
	}

	static int32_t __cdecl OutOfMemoryHandlerAfx(size_t /* nSize */) throw()
	{
		return 0;
	}
};

NoThrowNew initNoThrowNew;
