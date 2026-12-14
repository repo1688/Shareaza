cmake_minimum_required(VERSION 3.24)

if(NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type")
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS
        Debug Release RelWithDebInfo MinSizeRel
    )
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(Shareaza LANGUAGES C CXX RC)
else()
    enable_language(RC)
endif()

set(CMAKE_PREFIX_PATH "G:/Shareaza/vcpkg_installed/x64-windows-static/x64-windows-static" CACHE PATH "Additional install prefixes")

if(NOT WIN32 OR NOT MSVC)
    message(FATAL_ERROR "Shareaza requires Windows and MSVC.")
endif()

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

foreach(_shareaza_library HashLib RegExp)
    if(NOT TARGET ${_shareaza_library})
        add_subdirectory(
            "${CMAKE_CURRENT_SOURCE_DIR}/../${_shareaza_library}"
            "${CMAKE_BINARY_DIR}/shareaza_deps/${_shareaza_library}"
        )
    endif()
endforeach()

set(MINIUPNPC_USE_STATIC_LIBS ON)
if(POLICY CMP0167)
  cmake_policy(SET CMP0167 NEW)
endif()

#find_package(Boost REQUIRED COMPONENTS array)
find_package(boost_array REQUIRED CONFIG)
find_package(Boost CONFIG REQUIRED COMPONENTS
    array
    bind
    core
    ptr_container
    smart_ptr
    type_traits
    utility
)
find_package(BZip2 REQUIRED)
find_package(ZLIB CONFIG REQUIRED COMPONENTS static)
find_package(unofficial-sqlite3 CONFIG REQUIRED)
find_package(miniupnpc CONFIG REQUIRED)
find_package(OpenSSL REQUIRED)

set(SHAREAZA_SOURCES
    AlbumFolder.cpp
    AntiVirus.cpp
    Application.cpp
    AutocompleteEdit.cpp
    BENode.cpp
    BTClient.cpp
    BTClients.cpp
    BTInfo.cpp
    BTPacket.cpp
    BTTrackerRequest.cpp
    Buffer.cpp
    ChatCore.cpp
    ChatSession.cpp
    CollectionFile.cpp
    ComboListCtrl.cpp
    ComMenu.cpp
    ComObject.cpp
    ComToolbar.cpp
    Connection.cpp
    CoolInterface.cpp
    CoolMenu.cpp
    CrawlSession.cpp
    CtrlCoolBar.cpp
    CtrlCoolMenuBar.cpp
    CtrlCoolTip.cpp
    CtrlDownloads.cpp
    CtrlDownloadTabBar.cpp
    CtrlDownloadTip.cpp
    CtrlDragList.cpp
    CtrlFontCombo.cpp
    CtrlHomePanel.cpp
    CtrlHomeSearch.cpp
    CtrlHomeView.cpp
    CtrlIconButton.cpp
    CtrlLibraryAlbumView.cpp
    CtrlLibraryCollectionView.cpp
    CtrlLibraryDetailView.cpp
    CtrlLibraryFileView.cpp
    CtrlLibraryFrame.cpp
    CtrlLibraryHeaderBar.cpp
    CtrlLibraryHeaderPanel.cpp
    CtrlLibraryHistoryPanel.cpp
    CtrlLibraryMetaPanel.cpp
    CtrlLibraryThumbView.cpp
    CtrlLibraryTileView.cpp
    CtrlLibraryTip.cpp
    CtrlLibraryTreeView.cpp
    CtrlLibraryView.cpp
    CtrlMainTabBar.cpp
    CtrlMatch.cpp
    CtrlMatchTip.cpp
    CtrlMonitorBar.cpp
    CtrlPanel.cpp
    CtrlRichTaskBox.cpp
    CtrlSchema.cpp
    CtrlSchemaCombo.cpp
    CtrlSearchDetailPanel.cpp
    CtrlSearchPanel.cpp
    CtrlSharedFolder.cpp
    CtrlTaskPanel.cpp
    CtrlText.cpp
    CtrlTipAlbum.cpp
    CtrlTipFolder.cpp
    CtrlUploads.cpp
    CtrlUploadTip.cpp
    CtrlWeb.cpp
    CtrlWndTabBar.cpp
    Datagram.cpp
    DatagramPart.cpp
    Datagrams.cpp
    DCClient.cpp
    DCClients.cpp
    DCNeighbour.cpp
    DCPacket.cpp
    DDEServer.cpp
    DiscoveryServices.cpp
    DlgMessage.cpp
    DlgSkinDialog.cpp
    DlgSplash.cpp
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
    DownloadTransferHTTPS.cpp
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
    EDPartImporter.cpp
    Emoticons.cpp
    FileExecutor.cpp
    Firewall.cpp
    Flags.cpp
    FontManager.cpp
    FragmentBar.cpp
    FragmentedFile.cpp
    G1Neighbour.cpp
    G1Packet.cpp
    G2Neighbour.cpp
    G2Packet.cpp
    GGEP.cpp
    GProfile.cpp
    GraphBase.cpp
    GraphItem.cpp
    GraphLine.cpp
    Handshake.cpp
    Handshakes.cpp
    HashDatabase.cpp
    HostBrowser.cpp
    HostCache.cpp
    HttpRequest.cpp
    HubHorizon.cpp
    IEProtocol.cpp
    ImageFile.cpp
    ImageServices.cpp
    Kademlia.cpp
    Library.cpp
    LibraryBuilder.cpp
    LibraryBuilderInternals.cpp
    LibraryBuilderPlugins.cpp
    LibraryDictionary.cpp
    LibraryFolders.cpp
    LibraryHistory.cpp
    LibraryList.cpp
    LibraryMaps.cpp
    LiveList.cpp
    LiveListSizer.cpp
    LocalSearch.cpp
    Magnet.cpp
    ManagedSearch.cpp
    MatchListView.cpp
    MatchObjects.cpp
    MetaList.cpp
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
    Plugins.cpp
    PongCache.cpp
    QueryHashGroup.cpp
    QueryHashMaster.cpp
    QueryHashTable.cpp
    QueryHit.cpp
    QueryKeys.cpp
    QuerySearch.cpp
    Registry.cpp
    RelatedSearch.cpp
    Remote.cpp
    ResultFilters.cpp
    RichDocument.cpp
    RichElement.cpp
    RichFragment.cpp
    RichViewCtrl.cpp
    RouteCache.cpp
    Scheduler.cpp
    Schema.cpp
    SchemaCache.cpp
    SchemaChild.cpp
    SchemaMember.cpp
    SearchManager.cpp
    SecureRule.cpp
    Security.cpp
    Settings.cpp
    ShakeNeighbour.cpp
    Shareaza.cpp
    ShareazaDataSource.cpp
    ShareazaFile.cpp
    ShareazaThread.cpp
    ShareazaURL.cpp
    SharedFile.cpp
    SharedFolder.cpp
    ShellIcons.cpp
    Skin.cpp
    SkinWindow.cpp
    SQLite.cpp
    Statistics.cpp
    StdAfx.cpp
    Strings.cpp
    ThumbCache.cpp
    Transfer.cpp
    TransferFile.cpp
    Transfers.cpp
    UIHost.cpp
    UIHostWin.cpp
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
    UPnPFinder.cpp
    UPnPNAT.cpp
    VendorCache.cpp
    VersionChecker.cpp
    WindowManager.cpp
    WndBaseMatch.cpp
    WndChat.cpp
    WndChild.cpp
    WndDownloads.cpp
    WndHashProgressBar.cpp
    WndHome.cpp
    WndLibrary.cpp
    WndMain.cpp
    WndPanel.cpp
    WndPlugin.cpp
    WndSearch.cpp
    WndSystem.cpp
    WndUploads.cpp
    XML.cpp
    XMLCOM.cpp
    ZIPFile.cpp
    ZLibWarp.cpp
    Hashes/HashDescriptors.cpp
    Hashes/HashStringConversion.cpp
)

set(SHAREAZA_MIDL_HEADER "${CMAKE_CURRENT_BINARY_DIR}/ShareazaOM.h")
set(SHAREAZA_MIDL_IID "${CMAKE_CURRENT_BINARY_DIR}/Shareaza_i.c")
set(SHAREAZA_TYPELIB "${CMAKE_CURRENT_BINARY_DIR}/Shareaza.tlb")

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(_shareaza_midl_arch x64)
    set(_shareaza_midl_env x64)
else()
    set(_shareaza_midl_arch x86)
    set(_shareaza_midl_env win32)
endif()

get_filename_component(_shareaza_rc_dir "${CMAKE_RC_COMPILER}" DIRECTORY)
get_filename_component(_shareaza_sdk_bin_dir "${_shareaza_rc_dir}" DIRECTORY)
set(_shareaza_sdk_roots "$ENV{WindowsSdkDir}")
if(CMAKE_HOST_WIN32)
    cmake_host_system_information(RESULT _shareaza_kits_root
        QUERY WINDOWS_REGISTRY "HKLM/SOFTWARE/Microsoft/Windows Kits/Installed Roots"
        VALUE KitsRoot10
        VIEW 64
    )
    if(_shareaza_kits_root)
        list(APPEND _shareaza_sdk_roots "${_shareaza_kits_root}")
    endif()
endif()

find_program(MIDL_EXECUTABLE
    NAMES midl.exe
    HINTS
        "${_shareaza_rc_dir}"
        "${_shareaza_sdk_bin_dir}/${_shareaza_midl_arch}"
    PATHS ${_shareaza_sdk_roots}
    PATH_SUFFIXES
        "bin/${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}/${_shareaza_midl_arch}"
        "bin/${_shareaza_midl_arch}"
    REQUIRED
)

# 允许工具链提供 MIDL 预处理器的绝对路径与头文件搜索路径，
# 使 MIDL 无需 Visual Studio 开发者环境即可运行。
set(_shareaza_midl_cpp_args "")
if(SHAREAZA_MIDL_CPP_CMD)
    list(APPEND _shareaza_midl_cpp_args /cpp_cmd "${SHAREAZA_MIDL_CPP_CMD}")
endif()

set(_shareaza_midl_env_cmd "")
if(SHAREAZA_MIDL_INCLUDE)
    string(REPLACE ";" "\\;" _shareaza_midl_include_escaped "${SHAREAZA_MIDL_INCLUDE}")
    set(_shareaza_midl_env_cmd "${CMAKE_COMMAND}" -E env "INCLUDE=${_shareaza_midl_include_escaped}")
endif()

add_custom_command(
    OUTPUT
        "${SHAREAZA_MIDL_HEADER}"
        "${SHAREAZA_MIDL_IID}"
        "${SHAREAZA_TYPELIB}"
    COMMAND ${_shareaza_midl_env_cmd} "${MIDL_EXECUTABLE}"
        /nologo
        /char signed
        /env ${_shareaza_midl_env}
        /target NT60
        ${_shareaza_midl_cpp_args}
        /h "${SHAREAZA_MIDL_HEADER}"
        /iid "${SHAREAZA_MIDL_IID}"
        /tlb "${SHAREAZA_TYPELIB}"
        "${CMAKE_CURRENT_SOURCE_DIR}/Shareaza.idl"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Shareaza.idl"
    COMMENT "Generating Shareaza COM definitions"
    VERBATIM
)
add_custom_target(ShareazaMIDL
    DEPENDS
        "${SHAREAZA_MIDL_HEADER}"
        "${SHAREAZA_MIDL_IID}"
        "${SHAREAZA_TYPELIB}"
)

# revision.h is generated by revision.js in Visual Studio and is not tracked.
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/revision.h")
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/revision.h"
        "#pragma once\n"
        "#define __REVISION__ \"0\"\n"
        "#define __REVISION_DATE__ \"\"\n"
    )
endif()

set(CMAKE_MFC_FLAG 1)

add_executable(Shareaza WIN32
    ${SHAREAZA_SOURCES}
    ${SHAREAZA_MIDL_IID}
    Shareaza.rc
)

if(CMAKE_GENERATOR MATCHES "Visual Studio")
    target_sources(Shareaza PRIVATE compatibility.manifest)
elseif(MSVC)
    target_link_options(Shareaza PRIVATE
        "/MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/compatibility.manifest"
    )
endif()

# Drop unreferenced functions/data and fold identical COMDATs to shrink the exe.
if(MSVC)
    target_link_options(Shareaza PRIVATE "/OPT:REF" "/OPT:ICF")
endif()

target_precompile_headers(Shareaza PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/StdAfx.h"
)

# The MIDL-generated .c file must not receive the C++ precompiled header.
set_source_files_properties(${SHAREAZA_MIDL_IID} PROPERTIES
    SKIP_PRECOMPILE_HEADERS ON
)

target_include_directories(Shareaza PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}"
)
add_dependencies(Shareaza ShareazaMIDL)

target_compile_definitions(Shareaza PRIVATE
    WIN32
    _WINDOWS
    _SHAREAZA
    ZLIB_WINAPI
    ZLIB_STATIC
    SHAREAZA_USE_VCPKG
    _SCL_SECURE_NO_WARNINGS
    _WINSOCK_DEPRECATED_NO_WARNINGS
    $<$<CONFIG:Debug>:_DEBUG>
    $<$<CONFIG:Release>:NDEBUG>
)

if(MSVC)
    # Set /W0 in place so the compiler does not warn D9025 about overriding /W3.
    string(REPLACE "/W3" "/W0" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    string(REPLACE "/W3" "/W0" CMAKE_C_FLAGS "${CMAKE_C_FLAGS}")
endif()

set_source_files_properties(Shareaza.rc PROPERTIES
    OBJECT_DEPENDS "${SHAREAZA_TYPELIB}"
    COMPILE_OPTIONS "/I\"${CMAKE_CURRENT_BINARY_DIR}\""
)

target_link_libraries(Shareaza PRIVATE
    HashLib
    RegExp
    Boost::array
    Boost::bind
    Boost::core
    Boost::ptr_container
    Boost::smart_ptr
    Boost::type_traits
    Boost::utility
    BZip2::BZip2
    ZLIB::ZLIBSTATIC
    unofficial::sqlite3::sqlite3
    miniupnpc::miniupnpc
    OpenSSL::SSL
    OpenSSL::Crypto
    crypt32
    bcrypt
    advapi32
    user32
    secur32
    rasapi32
    winmm
    version
    ws2_32
    wininet
    iphlpapi
    msi
    powrprof
    mstask
    windowscodecs
)

if(MSVC AND CMAKE_MFC_FLAG EQUAL 1)
    # Static Unicode MFC provides wWinMain, so the CRT entry must match it.
    target_link_libraries(Shareaza PRIVATE
        $<$<CONFIG:Debug>:uafxcwd>
        $<$<NOT:$<CONFIG:Debug>>:uafxcw>
    )
    target_link_options(Shareaza PRIVATE "/ENTRY:wWinMainCRTStartup")
endif()
