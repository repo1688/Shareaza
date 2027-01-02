cmake_minimum_required(VERSION 3.24)

if(NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "MinSizeRel" CACHE STRING "Build type")
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS
        Debug MinSizeRel
    )
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    if(WIN32)
        project(Shareaza LANGUAGES C CXX RC)
    else()
        project(Shareaza LANGUAGES C CXX)
    endif()
else()
    if(WIN32)
        enable_language(RC)
    endif()
endif()

if(WIN32)
    set(_shareaza_vcpkg "${CMAKE_CURRENT_SOURCE_DIR}/../vcpkg_installed/x64-windows-static/x64-windows-static")
    if(EXISTS "${_shareaza_vcpkg}")
        list(PREPEND CMAKE_PREFIX_PATH "${_shareaza_vcpkg}")
    endif()
endif()

if(WIN32 AND NOT MSVC)
    message(FATAL_ERROR "Windows builds require an MSVC-compatible toolchain.")
endif()

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(MINIUPNPC_USE_STATIC_LIBS ON)
if(POLICY CMP0167)
  cmake_policy(SET CMP0167 NEW)
endif()

# vcpkg 导入目标只带 Debug / Release 两种配置；MinSizeRel 未显式映射时
# 会回落到 IMPORTED_CONFIGURATIONS 首项（字母序为 Debug），
# 与 Release CRT 目标混链触发 _ITERATOR_DEBUG_LEVEL 不匹配。统一映射到 Release。
set(CMAKE_MAP_IMPORTED_CONFIG_MINSIZEREL "Release")

if(WIN32)
    find_package(BZip2 REQUIRED)
    find_package(ZLIB CONFIG REQUIRED COMPONENTS static)
    find_package(miniupnpc CONFIG REQUIRED)
    find_package(tinyxml2 CONFIG REQUIRED)
    find_package(OpenSSL REQUIRED)
    find_package(libuv CONFIG REQUIRED)
    set(SHAREAZA_UV_LIB libuv::uv_a)
    set(SHAREAZA_MINIUPNPC_LIB miniupnpc::miniupnpc)
    set(SHAREAZA_ZLIB_LIB ZLIB::ZLIBSTATIC)
else()
    find_package(PkgConfig REQUIRED)
    find_package(BZip2 REQUIRED)
    find_package(ZLIB REQUIRED)
    find_package(tinyxml2 CONFIG REQUIRED)
    find_package(OpenSSL REQUIRED)
    pkg_check_modules(LIBUV REQUIRED IMPORTED_TARGET libuv)
    pkg_check_modules(MINIUPNPC REQUIRED IMPORTED_TARGET miniupnpc)
    # Debian's OpenSSLConfig / tinyxml2Config set config-less (or NONE) IMPORTED_LOCATION;
    # materialize the mapped Release configuration so MinSizeRel resolves cleanly.
    foreach(_unix_imported_target OpenSSL::SSL OpenSSL::Crypto tinyxml2::tinyxml2)
        get_target_property(_unix_imported_location ${_unix_imported_target} IMPORTED_LOCATION)
        if(NOT _unix_imported_location)
            get_target_property(_unix_imported_location ${_unix_imported_target} IMPORTED_LOCATION_NONE)
        endif()
        if(_unix_imported_location)
            set_target_properties(${_unix_imported_target} PROPERTIES
                IMPORTED_CONFIGURATIONS "RELEASE"
                IMPORTED_LOCATION_RELEASE "${_unix_imported_location}"
            )
        endif()
    endforeach()
    set(SHAREAZA_UV_LIB PkgConfig::LIBUV)
    set(SHAREAZA_MINIUPNPC_LIB PkgConfig::MINIUPNPC)
    set(SHAREAZA_ZLIB_LIB ZLIB::ZLIB)
endif()

set(SHAREAZA_SOURCES
    BENode.cpp
    BTClient.cpp
    BTClients.cpp
    BTInfo.cpp
    BTPacket.cpp
    BTTrackerRequest.cpp
    Buffer.cpp
    BufferCompression.cpp
    Connection.cpp
    CrawlSession.cpp
    Datagram.cpp
    DatagramPart.cpp
    Datagrams.cpp
    DCClient.cpp
    DCClients.cpp
    DCNeighbour.cpp
    DCPacket.cpp
    DiscoveryServices.cpp
    ED2K.cpp
    Download.cpp
    DownloadBase.cpp
    DownloadGroup.cpp
    DownloadGroups.cpp
    Downloads.cpp
    DownloadSource.cpp
    DownloadTask.cpp
    DownloadTransfer.cpp
    DownloadTransferBT.cpp
    DownloadTransferDC.cpp
    DownloadTransferED2K.cpp
    DownloadTransferFTP.cpp
    DownloadTransferHTTP.cpp
    DownloadWithExtras.cpp
    DownloadWithFile.cpp
    DownloadWithSearch.cpp
    DownloadWithSources.cpp
    DownloadWithTiger.cpp
    DownloadWithTorrent.cpp
    DownloadWithTransfers.cpp
    EDClient.cpp
    EDClients.cpp
    EDNeighbour.cpp
    EDPacket.cpp
    FragmentedFile.cpp
    G1Neighbour.cpp
    G1Packet.cpp
    G2Neighbour.cpp
    G2Packet.cpp
    GGEP.cpp
    GProfile.cpp
    Handshake.cpp
    Handshakes.cpp
    HeadlessIPC.cpp
    HashDatabase.cpp
    HostCache.cpp
    HttpRequest.cpp
    HubHorizon.cpp
    Kademlia.cpp
    Library.cpp
    LibraryBuilder.cpp
    LibraryDictionary.cpp
    LibraryFolders.cpp
    LibraryHistory.cpp
    LibraryMaps.cpp
    LocalSearch.cpp
    ManagedSearch.cpp
    MatchObjects.cpp
    MiniUPnP.cpp
    Neighbour.cpp
    Neighbours.cpp
    NeighboursBase.cpp
    NeighboursWithConnect.cpp
    NeighboursWithED2K.cpp
    NeighboursWithG1.cpp
    NeighboursWithG2.cpp
    NeighboursWithRouting.cpp
    Network.cpp
    Packet.cpp
    PacketBuffer.cpp
    PongCache.cpp
    QueryHashGroup.cpp
    QueryHashMaster.cpp
    QueryHashTable.cpp
    QueryHit.cpp
    QueryKeys.cpp
    QuerySearch.cpp
    Registry.cpp
    ResultFilters.cpp
    RouteCache.cpp
    Scheduler.cpp
    Schema.cpp
    SchemaCache.cpp
    SchemaMember.cpp
    SearchManager.cpp
    SecureRule.cpp
    Security.cpp
    Settings.cpp
    ShakeNeighbour.cpp
    Shareaza.cpp
    ShareazaFile.cpp
    ShareazaThread.cpp
    ShareazaURL.cpp
    SharedFile.cpp
    SharedFolder.cpp
    StdAfx.cpp
    Strings.cpp
    Transfer.cpp
    TransferFile.cpp
    TigerTree.cpp
    Transfers.cpp
    UVLoop.cpp
    UploadFile.cpp
    UploadFiles.cpp
    UploadQueue.cpp
    UploadQueues.cpp
    Uploads.cpp
    UploadTransfer.cpp
    UploadTransferBT.cpp
    UploadTransferDC.cpp
    UploadTransferED2K.cpp
    UploadTransferHTTP.cpp
    VendorCache.cpp
    XML.cpp
    ZLibWarp.cpp
    Hashes/HashDescriptors.cpp
    Hashes/HashStringConversion.cpp
)

# revision.h is generated by revision.js in Visual Studio and is not tracked.
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/revision.h")
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/revision.h"
        "#pragma once\n"
        "#define __REVISION__ \"0\"\n"
        "#define __REVISION_DATE__ \"\"\n"
    )
endif()

# 深度去 GUI 阶段 4：CONSOLE 子系统，无窗口、无消息泵；
# 入口为 Shareaza.cpp 的标准 main，命令行参数在入口转为 UTF-16。
set(SHAREAZA_PLATFORM_SOURCES)
if(WIN32)
    list(APPEND SHAREAZA_PLATFORM_SOURCES Shareaza.rc)
endif()

add_executable(Shareaza
    ${SHAREAZA_SOURCES}
    ${SHAREAZA_PLATFORM_SOURCES}
)

if(WIN32)
    if(CMAKE_GENERATOR MATCHES "Visual Studio")
        target_sources(Shareaza PRIVATE compatibility.manifest)
    elseif(MSVC)
        target_link_options(Shareaza PRIVATE
            "/MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/compatibility.manifest"
        )
    endif()
endif()

# Drop unreferenced functions/data and fold identical COMDATs to shrink the exe.
if(MSVC)
    target_link_options(Shareaza PRIVATE "/OPT:REF" "/OPT:ICF")
else()
    # std::format and if constexpr require C++20 on GCC/Clang.
    set_target_properties(Shareaza PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
endif()

# MinSizeRel 体积压缩：clang-cl 下使用 -Oz（比 /O1 的 -Os 更激进地优化体积）
# 并启用 thin LTO，让链接器跨翻译单元内联/去重/裁剪不可达函数。
# 通过 CMAKE_CXX_FLAGS 注入，避免 RC 编译器收到 C/C++ 专用参数。
if(MSVC AND CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND
   CMAKE_BUILD_TYPE STREQUAL "MinSizeRel")
    string(APPEND CMAKE_CXX_FLAGS " -flto=thin /clang:-Oz /GR-")
    add_link_options("-flto=thin")
endif()
if(NOT MSVC AND CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND
   CMAKE_BUILD_TYPE STREQUAL "MinSizeRel")
    # Append to the per-config flags so -Oz comes after CMake's default -Os.
    # Full LTO (-flto) must be on both the compile and link sides: it produces
    # LLVM bitcode objects and lets lld optimize across all translation units.
    string(APPEND CMAKE_CXX_FLAGS_MINSIZEREL " -Oz -flto -fno-rtti -ffunction-sections -fdata-sections")
    string(APPEND CMAKE_C_FLAGS_MINSIZEREL " -Oz -flto -ffunction-sections -fdata-sections")
    target_link_options(Shareaza PRIVATE "-flto" "-Wl,--gc-sections" "-Wl,--icf=all" "-s")
endif()
if(NOT MSVC AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND
   CMAKE_BUILD_TYPE STREQUAL "MinSizeRel")
    # Equivalent of MSVC /Gy /Gw + /OPT:REF /OPT:ICF: per-section code/data so
    # --gc-sections can drop unreferenced functions, plus full symbol stripping.
    string(APPEND CMAKE_CXX_FLAGS " -Os -flto=auto -fno-rtti -ffunction-sections -fdata-sections")
    string(APPEND CMAKE_C_FLAGS " -Os -flto=auto -ffunction-sections -fdata-sections")
    target_link_options(Shareaza PRIVATE "-Wl,--gc-sections" "-s")
endif()

# clang-cl 的 PCH 反序列化会丢失 MSVC intrinsic 的 builtin 属性，导致 UCRT
# wchar.h 中 wmemchr() 的 SSE2 实现生成 _mm_* 外部符号而链接失败。PCH 仅用于
# 加速编译，关闭后所有 TU 直接看到完整头文件，intrinsic 正常内联。
if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_precompile_headers(Shareaza PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/StdAfx.h"
    )
endif()

target_include_directories(Shareaza PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}"
)
if(WIN32)
    # Required for <Hashes.hpp> in StdAfx.h; on Unix the build-tree copy below
    # provides it, and adding this directory would shadow glibc's <strings.h>.
    target_include_directories(Shareaza PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
endif()
if(NOT WIN32)
    # GCC rejects an explicit specialization inside a class template. Keep the
    # external Hashes/ tree untouched: compile a build-tree copy where the
    # specialization is expressed as standard C++20 if constexpr recursion.
    set(_hashes_shim_dir "${CMAKE_BINARY_DIR}/hashes-unix-src")
    file(MAKE_DIRECTORY "${_hashes_shim_dir}/Hashes")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/Hashes.hpp"
        "${_hashes_shim_dir}/Hashes.hpp" COPYONLY)
    file(RELATIVE_PATH _hashes_stdafx_rel "${_hashes_shim_dir}/Hashes"
        "${CMAKE_CURRENT_SOURCE_DIR}/StdAfx.h")
    file(GLOB _hashes_files "${CMAKE_CURRENT_SOURCE_DIR}/Hashes/*")
    foreach(_src IN LISTS _hashes_files)
        if(EXISTS "${_src}" AND NOT IS_DIRECTORY "${_src}")
            get_filename_component(_name "${_src}" NAME)
            configure_file("${_src}" "${_hashes_shim_dir}/Hashes/${_name}" COPYONLY)
            if(_name MATCHES "\\.cpp$")
                file(READ "${_hashes_shim_dir}/Hashes/${_name}" _copy_src)
                # Keep the dependency on StdAfx.h: GCC picks it up via PCH, but
                # Clang builds without PCH and these TUs must include it explicitly.
                string(REGEX REPLACE "#include \"\.\.\\\\StdAfx\\.h\""
                    "#include \"${_hashes_stdafx_rel}\"" _copy_src "${_copy_src}")
                file(WRITE "${_hashes_shim_dir}/Hashes/${_name}" "${_copy_src}")
            endif()
        endif()
    endforeach()
    file(READ "${_hashes_shim_dir}/Hashes/CheckingPolicies.hpp" _checking_src)
    string(REGEX REPLACE
        "template<> struct CheckHelper< 1 >[ \t\r\n]*\\{[ \t\r\n]*bool operator\\(\\)\\(const_iterator storage\\)[ \t\r\n]*\\{[ \t\r\n]*return \\*storage != 0;[ \t\r\n]*\\}[ \t\r\n]*\\};"
        "" _checking_src "${_checking_src}")
    string(REGEX REPLACE
        "return \\*storage != 0[ \t\r\n]*\\|\\|[ \t\r\n]*CheckHelper< index - 1 >\\(\\)\\( storage \\+ 1 \\);"
        "if constexpr ( index == 1 ) return *storage != 0; else return *storage != 0 || CheckHelper< index - 1 >()( storage + 1 );"
        _checking_src "${_checking_src}")
    string(FIND "${_checking_src}" "template<> struct CheckHelper< 1 >" _remaining_spec)
    if(_remaining_spec GREATER -1)
        message(FATAL_ERROR "Hashes/CheckingPolicies.hpp specialization patch failed")
    endif()
    file(WRITE "${_hashes_shim_dir}/Hashes/CheckingPolicies.hpp" "${_checking_src}")
    target_include_directories(Shareaza BEFORE PRIVATE "${_hashes_shim_dir}")
    # The originals include "..\\StdAfx.h" (Windows-only separator) and rely on
    # the MSVC include path; compile the patched build-tree copies on Unix so
    # both GCC and Clang (which builds without PCH here) see the real StdAfx.h.
    get_target_property(_shareaza_sources Shareaza SOURCES)
    list(REMOVE_ITEM _shareaza_sources
        Hashes/HashDescriptors.cpp
        Hashes/HashStringConversion.cpp
        "${CMAKE_CURRENT_SOURCE_DIR}/Hashes/HashDescriptors.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/Hashes/HashStringConversion.cpp"
    )
    list(APPEND _shareaza_sources
        "${_hashes_shim_dir}/Hashes/HashDescriptors.cpp"
        "${_hashes_shim_dir}/Hashes/HashStringConversion.cpp"
    )
    set_property(TARGET Shareaza PROPERTY SOURCES "${_shareaza_sources}")

    # External dht/ stays untouched: materialize a build-tree copy where the
    # Win32-only gettimeofday fallback is skipped on POSIX (native glibc is used).
    set(_dht_shim_dir "${CMAKE_BINARY_DIR}/dht-unix-src")
    file(MAKE_DIRECTORY "${_dht_shim_dir}/dht")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/dht/dht.h"
        "${_dht_shim_dir}/dht/dht.h" COPYONLY)
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/dht/dht.c" _dht_src)
    string(REPLACE "#if defined(__MINGW32__)"
        "#if defined(__MINGW32__) || defined(__unix__) || defined(__APPLE__)" _dht_src "${_dht_src}")
    string(REPLACE "#elif !defined(gettimeofday)"
        "#elif !defined(__unix__) && !defined(__APPLE__)" _dht_src "${_dht_src}")
    file(WRITE "${_dht_shim_dir}/dht/dht.c" "${_dht_src}")
    target_include_directories(Shareaza BEFORE PRIVATE "${_dht_shim_dir}")
endif()

target_compile_definitions(Shareaza PRIVATE
    _SHAREAZA
    $<$<CONFIG:Debug>:_DEBUG>
)
if(WIN32)
    target_compile_definitions(Shareaza PRIVATE
        ZLIB_STATIC
        SHAREAZA_USE_VCPKG
    )
endif()

if(WIN32)
    target_compile_definitions(Shareaza PRIVATE
        UNICODE
        _UNICODE
        WIN32
        _WINDOWS
        ZLIB_WINAPI
        _WIN32_WINNT=0x0601
        NOMINMAX
        _CRT_SECURE_NO_WARNINGS
    )
    if(MSVC)
        target_compile_definitions(Shareaza PRIVATE
            _SCL_SECURE_NO_WARNINGS
            _WINSOCK_DEPRECATED_NO_WARNINGS
        )
    endif()
    set_source_files_properties(Shareaza.rc PROPERTIES
        COMPILE_OPTIONS "/I\"${CMAKE_CURRENT_BINARY_DIR}\""
    )
endif()

if(MSVC)
    # Set /W0 in place so the compiler does not warn D9025 about overriding /W3.
    string(REPLACE "/W3" "/W0" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    string(REPLACE "/W3" "/W0" CMAKE_C_FLAGS "${CMAKE_C_FLAGS}")
endif()

set(SHAREAZA_WIN32_LIBS)
if(WIN32)
    # 仅保留实际产生导入表的系统库（其余 6 个已随去 GUI/CryptoAPI 消失）
    set(SHAREAZA_WIN32_LIBS
        crypt32
        advapi32
        user32
        version
        ws2_32
        iphlpapi
        shlwapi
    )
endif()

target_link_libraries(Shareaza PRIVATE
    BZip2::BZip2
    ${SHAREAZA_ZLIB_LIB}
    ${SHAREAZA_MINIUPNPC_LIB}
    tinyxml2::tinyxml2
    ${SHAREAZA_UV_LIB}
    OpenSSL::SSL
    OpenSSL::Crypto
    ${SHAREAZA_WIN32_LIBS}
)

if(NOT WIN32)
    target_link_libraries(Shareaza PRIVATE pthread ${CMAKE_DL_LIBS})
endif()

