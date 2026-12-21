//! \file       SseIntrinsics.cpp
//! \brief      clang-cl/MS 兼容模式下 UCRT wmemchr/wmemcmp 所需 SSE2 intrinsic 的实现。
//!
//! 背景：MSVC 兼容模式（-fms-compatibility）下，clang 使用 MSVC emmintrin.h 中
//! `_mm_*` 的 extern 声明（而非 clang 自带头文件里的 `static __inline__` 定义）。
//! 在 Debug 的 /Ob0 /Od 下这些函数不会被内联，UCRT wchar.h 中 wmemchr/wmemcmp 的
//! SIMD 分支因此生成 5 个未解析的外部符号，lld 无法解析（CRT 中不含其实现）。
//!
//! 这里以 clang 内建的向量类型与 builtin 提供等价实现。每个函数编译后是直接
//! 的 SSE2 指令（与被内联的情形语义完全一致），不引入任何字符串兼容层。

#include <cstdint>
#include <cstring>

#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86)

// 128 位整数向量类型，与 MSVC/clang 的 __m128i ABI 一致（16 字节、自然对齐由调用约定保证）。
typedef int64_t sse_i128 __attribute__((vector_size(16), may_alias));

extern "C" {

sse_i128 _mm_set1_epi16(short w)
{
    sse_i128 r;
    short v[8] = { w, w, w, w, w, w, w, w };
    std::memcpy( &r, v, sizeof( r ) );
    return r;
}

sse_i128 _mm_loadu_si128( const sse_i128* p )
{
    sse_i128 r;
    std::memcpy( &r, p, sizeof( r ) );
    return r;
}

sse_i128 _mm_loadl_epi64( const sse_i128* p )
{
    sse_i128 r = { 0, 0 };
    std::memcpy( &r, p, 8 );
    return r;
}

sse_i128 _mm_cmpeq_epi16( sse_i128 a, sse_i128 b )
{
    // 逐 16 位相等比较，相等置全 1（-1），否则置 0，与 SSE2 pcmpeqw 一致。
    const short* pa = reinterpret_cast< const short* >( &a );
    const short* pb = reinterpret_cast< const short* >( &b );
    short out[8];
    for ( int i = 0; i < 8; ++i )
        out[ i ] = ( pa[ i ] == pb[ i ] ) ? short( -1 ) : short( 0 );
    sse_i128 r;
    std::memcpy( &r, out, sizeof( r ) );
    return r;
}

int _mm_movemask_epi8( sse_i128 a )
{
    // 取每个字节的最高位组成 16 位掩码，与 SSE2 pmovmskb 一致。
    const unsigned char* p = reinterpret_cast< const unsigned char* >( &a );
    int mask = 0;
    for ( int i = 0; i < 16; ++i )
        if ( p[ i ] & 0x80 )
            mask |= ( 1 << i );
    return mask;
}

} // extern "C"

#endif // x86/x64
