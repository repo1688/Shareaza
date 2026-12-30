cmake_minimum_required(VERSION 3.10)



if(MSVC)

    if(POLICY CMP0167)
      cmake_policy(SET CMP0167 NEW)
    endif()

    cmake_policy(SET CMP0091 NEW)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

    # MSVC 工具链与 Windows SDK 的 include/lib 由 CMake 自动探测，
    # 不再硬编码本机安装目录；vcpkg 前缀按源码树位置推导。
    set(_shareaza_vcpkg "${CMAKE_CURRENT_SOURCE_DIR}/vcpkg_installed/x64-windows-static/x64-windows-static")
    if(EXISTS "${_shareaza_vcpkg}")
        list(PREPEND CMAKE_PREFIX_PATH "${_shareaza_vcpkg}")
    endif()
endif()

project(Shareaza)

if(MSVC)
    # Static CRT (/MT) is required by the x64-windows-static packages and keeps
    # the executable free of runtime DLL dependencies (MFC no longer linked).
    # Warning level is rewritten in place to avoid D9025 ("overriding /W3 with /W0").
    foreach(_cfg DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
        string(REPLACE "/MDd" "/MTd" CMAKE_CXX_FLAGS_${_cfg} "${CMAKE_CXX_FLAGS_${_cfg}}")
        string(REPLACE "/MD" "/MT" CMAKE_CXX_FLAGS_${_cfg} "${CMAKE_CXX_FLAGS_${_cfg}}")
        string(REPLACE "/MDd" "/MTd" CMAKE_C_FLAGS_${_cfg} "${CMAKE_C_FLAGS_${_cfg}}")
        string(REPLACE "/MD" "/MT" CMAKE_C_FLAGS_${_cfg} "${CMAKE_C_FLAGS_${_cfg}}")
        string(REPLACE "/W3" "/W0" CMAKE_CXX_FLAGS_${_cfg} "${CMAKE_CXX_FLAGS_${_cfg}}")
        string(REPLACE "/W3" "/W0" CMAKE_C_FLAGS_${_cfg} "${CMAKE_C_FLAGS_${_cfg}}")
    endforeach()
    string(REPLACE "/W3" "/W0" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    string(REPLACE "/W3" "/W0" CMAKE_C_FLAGS "${CMAKE_C_FLAGS}")
    # Incremental linking cannot emit the intermediate manifest that CMake merges.
    string(REPLACE "/INCREMENTAL" "/INCREMENTAL:NO" CMAKE_EXE_LINKER_FLAGS_DEBUG "${CMAKE_EXE_LINKER_FLAGS_DEBUG}")
    # Function-/data-level COMDAT sections, so the linker can drop unreferenced code.
    add_compile_options(/Gy /Gw)
endif()

#add_executable(Shareaza main.cpp)

    #find_package(BZip2 REQUIRED)
    #target_link_libraries(main PRIVATE BZip2::BZip2)
    
    # this is heuristically generated, and may not be correct
  #find_package(miniupnpc CONFIG REQUIRED)
  #target_link_libraries(main PRIVATE miniupnpc::miniupnpc miniupnpc::miniupnpc-private)
  
  #find_package(OpenSSL REQUIRED)
  #target_link_libraries(main PRIVATE OpenSSL::SSL)
  #target_link_libraries(main PRIVATE OpenSSL::Crypto)
  
  
  #find_package(unofficial-sqlite3 CONFIG REQUIRED)
    #target_link_libraries(main PRIVATE unofficial::sqlite3::sqlite3)
    
    
     #find_package(ZLIB REQUIRED)
  #target_link_libraries(main PRIVATE ZLIB::ZLIB)
    

add_subdirectory(HashLib)
#add_subdirectory(sdk)
add_subdirectory(shareaza)
#add_subdirectory(TorrentWizard)
