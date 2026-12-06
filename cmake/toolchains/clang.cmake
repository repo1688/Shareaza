# -----------------------------------------------------------------------------
# clang.cmake - LLVM clang-cl (x64, MSVC ABI) CMake 工具链文件
#
# clang 安装目录：D:/tools/dev/clang（绝对路径）。
# 所有路径均为绝对路径。适用于 Ninja / NMake 等命令行生成器：
#   cmake -S G:/Shareaza -B G:/Shareaza/build/clang-x64 -G Ninja \
#         -DCMAKE_TOOLCHAIN_FILE=G:/Shareaza/cmake/toolchains/clang.cmake
#
# 说明：clang-cl 使用 MSVC ABI，因此仍需 MSVC 与 Windows SDK 的头文件/库；
#       这里显式给出其绝对路径，无需先进入 Visual Studio 开发者命令提示符。
# -----------------------------------------------------------------------------

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)

# --- LLVM / clang -----------------------------------------------------------
set(CLANG_ROOT "D:/tools/dev/clang")
set(CLANG_BIN  "${CLANG_ROOT}/bin")

# --- Visual Studio / MSVC 工具集（提供 C++ 标准库与 MFC）---------------------
set(MSVC_TOOLSET_ROOT "D:/tools/dev/ide/Community/VC/Tools/MSVC/14.52.37025")
set(MSVC_INCLUDE       "${MSVC_TOOLSET_ROOT}/include")
set(MSVC_ATLMFC_INCLUDE "${MSVC_TOOLSET_ROOT}/atlmfc/include")
set(MSVC_LIB           "${MSVC_TOOLSET_ROOT}/lib/x64")
set(MSVC_ATLMFC_LIB    "${MSVC_TOOLSET_ROOT}/atlmfc/lib/x64")

# --- Windows SDK ------------------------------------------------------------
set(WINSDK_ROOT    "D:/Windows Kits/10")
set(WINSDK_VERSION "10.0.26100.0")
set(WINSDK_BIN     "${WINSDK_ROOT}/bin/${WINSDK_VERSION}/x64")
set(WINSDK_INCLUDE "${WINSDK_ROOT}/Include/${WINSDK_VERSION}")
set(WINSDK_LIB     "${WINSDK_ROOT}/Lib/${WINSDK_VERSION}")

# --- 编译器与工具（绝对路径）------------------------------------------------
set(CMAKE_C_COMPILER   "${CLANG_BIN}/clang-cl.exe")
set(CMAKE_CXX_COMPILER "${CLANG_BIN}/clang-cl.exe")
set(CMAKE_LINKER       "${CLANG_BIN}/lld-link.exe")
set(CMAKE_AR           "${CLANG_BIN}/llvm-lib.exe")
# 资源编译器使用 Windows SDK 的 rc.exe：与 MIDL 同目录，便于项目查找 MIDL。
set(CMAKE_RC_COMPILER      "${WINSDK_BIN}/rc.exe")
set(CMAKE_RC_COMPILER_INIT "${WINSDK_BIN}/rc.exe")
set(CMAKE_MT               "${WINSDK_BIN}/mt.exe")

# --- MIDL 预处理（使用 MSVC cl.exe 的绝对路径与 SDK 头文件路径）------------
set(SHAREAZA_MIDL_CPP_CMD "${MSVC_TOOLSET_ROOT}/bin/Hostx64/x64/cl.exe"
    CACHE FILEPATH "C preprocessor used by MIDL")
set(SHAREAZA_MIDL_INCLUDE
    "${WINSDK_INCLUDE}/ucrt;${WINSDK_INCLUDE}/shared;${WINSDK_INCLUDE}/um;${WINSDK_INCLUDE}/winrt;${MSVC_INCLUDE}"
    CACHE STRING "INCLUDE paths used by MIDL's preprocessor")

# 关闭 Ninja 对 RC 的 cmcldeps 依赖扫描：它会用 clang 预处理 .rc，
# 而 MFC 的 afxres.rc 为 UTF-16 LE，clang 不支持；直接交由 rc.exe 处理。
set(CMAKE_NINJA_CMCLDEPS_RC 0)

# 项目为较旧的 MSVC 代码（仍使用 std::unary_function 等 C++17 已移除的特性），
# 与 MSVC 默认保持一致使用 C++14。
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

# --- 系统头文件搜索路径；-fuse-ld=lld 使 clang-cl 使用本机 lld -----------------
# -Wno-implicit-function-declaration：兼容旧代码（如 GeoIP.c）中的隐式函数声明，
# Clang 16+ 默认将其视为错误。
set(CMAKE_C_FLAGS_INIT
    "-fuse-ld=lld -Wno-implicit-function-declaration /I\"${MSVC_INCLUDE}\" /I\"${MSVC_ATLMFC_INCLUDE}\" /I\"${WINSDK_INCLUDE}/ucrt\" /I\"${WINSDK_INCLUDE}/shared\" /I\"${WINSDK_INCLUDE}/um\" /I\"${WINSDK_INCLUDE}/winrt\"")
set(CMAKE_CXX_FLAGS_INIT "/std:c++14 -Wno-c++11-narrowing -fuse-ld=lld /I\"${MSVC_INCLUDE}\" /I\"${MSVC_ATLMFC_INCLUDE}\" /I\"${WINSDK_INCLUDE}/ucrt\" /I\"${WINSDK_INCLUDE}/shared\" /I\"${WINSDK_INCLUDE}/um\" /I\"${WINSDK_INCLUDE}/winrt\"")

# --- 资源编译器搜索路径（MFC 的 afxres.h 等）-------------------------------
set(CMAKE_RC_FLAGS_INIT
    "/I\"${MSVC_ATLMFC_INCLUDE}\" /I\"${WINSDK_INCLUDE}/ucrt\" /I\"${WINSDK_INCLUDE}/shared\" /I\"${WINSDK_INCLUDE}/um\"")

# --- 链接库搜索路径 ---------------------------------------------------------
set(CMAKE_EXE_LINKER_FLAGS_INIT
    "/LIBPATH:\"${MSVC_LIB}\" /LIBPATH:\"${MSVC_ATLMFC_LIB}\" /LIBPATH:\"${WINSDK_LIB}/ucrt/x64\" /LIBPATH:\"${WINSDK_LIB}/um/x64\"")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${CMAKE_EXE_LINKER_FLAGS_INIT}")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "${CMAKE_EXE_LINKER_FLAGS_INIT}")

# --- MSVC 兼容运行时库（与本项目 CMakeLists 中的设置保持一致）---------------
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# --- 查找规则：编译/链接使用本机绝对路径，不重定向到根路径 ------------------
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE NEVER)
