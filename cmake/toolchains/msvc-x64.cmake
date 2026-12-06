# -----------------------------------------------------------------------------
# msvc-x64.cmake - MSVC 14.52 (x64) CMake 工具链文件
#
# 所有路径均为绝对路径。适用于 Ninja / NMake 等命令行生成器：
#   cmake -S G:/Shareaza -B G:/Shareaza/build/msvc-x64 -G Ninja \
#         -DCMAKE_TOOLCHAIN_FILE=G:/Shareaza/cmake/toolchains/msvc-x64.cmake
#
# 说明：显式设置 MSVC / Windows SDK 的 include 与 lib 搜索路径，
#       因此无需先进入 Visual Studio 开发者命令提示符。
# -----------------------------------------------------------------------------

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)

# --- Visual Studio / MSVC 工具集 --------------------------------------------
set(MSVC_TOOLSET_ROOT "D:/tools/dev/ide/Community/VC/Tools/MSVC/14.52.37025")
set(MSVC_HOST_BIN     "${MSVC_TOOLSET_ROOT}/bin/Hostx64/x64")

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
set(CMAKE_C_COMPILER   "${MSVC_HOST_BIN}/cl.exe")
set(CMAKE_CXX_COMPILER "${MSVC_HOST_BIN}/cl.exe")
set(CMAKE_LINKER       "${MSVC_HOST_BIN}/link.exe")
set(CMAKE_AR           "${MSVC_HOST_BIN}/lib.exe")
set(CMAKE_RC_COMPILER      "${WINSDK_BIN}/rc.exe")
set(CMAKE_RC_COMPILER_INIT "${WINSDK_BIN}/rc.exe")
set(CMAKE_MT               "${WINSDK_BIN}/mt.exe")

# --- MIDL 预处理（使其无需 Visual Studio 开发者环境）------------------------
set(SHAREAZA_MIDL_CPP_CMD "${MSVC_HOST_BIN}/cl.exe"
    CACHE FILEPATH "C preprocessor used by MIDL")
set(SHAREAZA_MIDL_INCLUDE
    "${WINSDK_INCLUDE}/ucrt;${WINSDK_INCLUDE}/shared;${WINSDK_INCLUDE}/um;${WINSDK_INCLUDE}/winrt;${MSVC_INCLUDE}"
    CACHE STRING "INCLUDE paths used by MIDL's preprocessor")

# --- 系统头文件搜索路径（无需 vcvars 环境）---------------------------------
set(CMAKE_C_FLAGS_INIT
    "/I\"${MSVC_INCLUDE}\" /I\"${MSVC_ATLMFC_INCLUDE}\" /I\"${WINSDK_INCLUDE}/ucrt\" /I\"${WINSDK_INCLUDE}/shared\" /I\"${WINSDK_INCLUDE}/um\" /I\"${WINSDK_INCLUDE}/winrt\"")
set(CMAKE_CXX_FLAGS_INIT "${CMAKE_C_FLAGS_INIT}")

# --- 资源编译器搜索路径（MFC 的 afxres.h 等）-------------------------------
set(CMAKE_RC_FLAGS_INIT
    "/I\"${MSVC_ATLMFC_INCLUDE}\" /I\"${WINSDK_INCLUDE}/ucrt\" /I\"${WINSDK_INCLUDE}/shared\" /I\"${WINSDK_INCLUDE}/um\"")

# --- 链接库搜索路径 ---------------------------------------------------------
set(CMAKE_EXE_LINKER_FLAGS_INIT
    "/LIBPATH:\"${MSVC_LIB}\" /LIBPATH:\"${MSVC_ATLMFC_LIB}\" /LIBPATH:\"${WINSDK_LIB}/ucrt/x64\" /LIBPATH:\"${WINSDK_LIB}/um/x64\"")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${CMAKE_EXE_LINKER_FLAGS_INIT}")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "${CMAKE_EXE_LINKER_FLAGS_INIT}")

# --- MSVC 运行时库（与本项目 CMakeLists 中的设置保持一致）-------------------
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# --- 查找规则：编译/链接使用本机绝对路径，不重定向到根路径 ------------------
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE NEVER)
