//! \file       StringCompat.h
//! \brief      MFC 移除阶段 5：CString 兼容层
//!
//! MFC 的 CString 并不是一个独立类，而是 ATL 头文件模板
//!     ATL::CStringT<TCHAR, StrTraitMFC_DLL<TCHAR> >
//! 的 typedef（见 afxstr.h）。模板本体（Format/Find/CompareNoCase/GetBuffer/
//! ReleaseBuffer/Tokenize/LoadString 等全部成员）完全在 cstringt.h 中以头文件
//! 形式实现，本身不引用任何 uafxcw 符号。
//!
//! StrTraitMFC_DLL 与纯 ATL 的 StrTraitATL 唯一的区别是下面两个静态函数，
//! 它们引用 MFC 全局状态（静态库 uafxcw 中的 AfxGetStringManager /
//! AfxFindStringResourceHandle）：
//!     GetDefaultManager()             -> AfxGetStringManager()
//!     FindStringResourceInstance(nID) -> AfxFindStringResourceHandle(nID)
//!
//! 本兼容层继承 MFC 使用的 ChTraitsCRT<TCHAR>（保证字符比较/格式化/转换语义
//! 与 MFC 完全一致），并把上述两个函数替换为纯头文件的等价实现：
//!     GetDefaultManager()             -> CAtlStringMgr::GetInstance()（进程堆单例）
//!     FindStringResourceInstance(nID) -> ::GetModuleHandle(NULL)（字符串资源在主 EXE）
//!
//! 于是上层 ~2000 处 CString 用法可通过 StdAfx.h 中一条宏重定向零改动切换，
//! 且工程代码不再直接实例化任何 MFC 字符串符号。MFC 头文件仍在前面完整包含，
//! 其自身声明不受影响；跨类型构造/赋值由 CStringT 自带的 CSimpleStringT
//! 转换构造完成（例如 CFileFind::GetFilePath() 返回的 MFC CString）。

#pragma once

#include <atlstr.h>		// CAtlStringMgr / IAtlStringMgr / StrTraitATL（_AFX 下不会重定义 CString）
#include <cstringt.h>	// ChTraitsCRT / CStringT（通常已由 afxstr.h 引入，这里显式保证）

//
// MFC CString 的纯 ATL 等价 traits。
// 继承 ChTraitsCRT<TCHAR> 与 MFC 的 StrTraitMFC_DLL<TCHAR> 使用同一字符特性基类
// （_wcsicmp / wcslen / FormatMessageW / 窄宽转换等语义逐字一致），
// 仅重写两个引用 MFC 全局态的入口。
//
template< typename TChar = TCHAR, class StringIterator = ATL::ChTraitsCRT< TChar > >
class CRazaStringTrait : public StringIterator
{
public:
	// 资源字符串定位：Shareaza 是单模块程序，所有字符串资源都在主 EXE 中。
	// 等价于 MFC AfxFindStringResourceHandle 在当前模块状态下的返回值。
	static HINSTANCE FindStringResourceInstance( UINT /*nID*/ ) noexcept
	{
		return ::GetModuleHandle( NULL );
	}

	// 默认字符串管理器：完全头文件实现（CWin32Heap + __declspec(selectany) 单例），
	// 不依赖 uafxcw 中的 AfxGetStringManager。
	static ATL::IAtlStringMgr* GetDefaultManager() noexcept
	{
		return ATL::CAtlStringMgr::GetInstance();
	}
};

// 兼容类型：与 MFC CString 同为 CStringT 模板实例，成员接口逐字一致。
// Unicode 构建下 TCHAR == wchar_t，因此 CRazaString 与 CRazaStringW 是同一类型，
// 保持 MFC 下 CString == CStringW 的等价关系。
typedef ATL::CStringT< TCHAR, CRazaStringTrait< TCHAR > > CRazaString;
typedef ATL::CStringT< wchar_t, CRazaStringTrait< wchar_t > > CRazaStringW;
typedef ATL::CStringT< char, CRazaStringTrait< char > > CRazaStringA;
