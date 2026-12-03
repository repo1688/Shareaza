cmake_minimum_required(VERSION 3.10)

project(Shareaza)

if(MSVC)


    include_directories("D:/tools/dev/ide/Community/VC/Tools/MSVC/14.52.37025/include")
    include_directories("D:/tools/dev/ide/Community/VC/Tools/MSVC/14.52.37025/ATLMFC/include")
    include_directories("D:/tools/dev/ide/Community/VC/Auxiliary/VS/include")
    include_directories("D:/Windows Kits/10/include/10.0.26100.0/ucrt")
    include_directories("D:/Windows Kits/10/include/10.0.26100.0/um")
    include_directories("D:/Windows Kits/10/include/10.0.26100.0/shared")
    include_directories("D:/Windows Kits/10/include/10.0.26100.0/winrt")
    include_directories("D:/Windows Kits/10/include/10.0.26100.0/cppwinrt")
    
    link_directories("D:/tools/dev/ide/Community/VC/Tools/MSVC/14.52.37025/ATLMFC/lib/x64")
    link_directories("D:/tools/dev/ide/Community/VC/Tools/MSVC/14.52.37025/lib/x64")
    link_directories("D:/Windows Kits/10/lib/10.0.26100.0/ucrt/x64")
    link_directories("D:/Windows Kits/10/lib/10.0.26100.0/um/x64")
    
    add_compile_options(/W0)


endif()

#add_executable(Shareaza main.cpp)

find_package(Boost REQUIRED COMPONENTS array)
    target_link_libraries(main PRIVATE Boost::array)
    
     find_package(boost_array REQUIRED CONFIG)
    target_link_libraries(main PRIVATE Boost::array)
    
    
    find_package(boost_core REQUIRED CONFIG)
    target_link_libraries(main PRIVATE Boost::core)
    
    
    find_package(Boost REQUIRED COMPONENTS bind)
    target_link_libraries(main PRIVATE Boost::bind)
    
    find_package(Boost REQUIRED COMPONENTS type_traits)
    target_link_libraries(main PRIVATE Boost::type_traits)
    
    find_package(Boost REQUIRED COMPONENTS utility)
    target_link_libraries(main PRIVATE Boost::utility)
    
    find_package(Boost REQUIRED COMPONENTS smart_ptr)
    target_link_libraries(main PRIVATE Boost::smart_ptr)
    
     find_package(Boost REQUIRED COMPONENTS ptr_container)
    target_link_libraries(main PRIVATE Boost::ptr_container)
    
    find_package(BZip2 REQUIRED)
    target_link_libraries(main PRIVATE BZip2::BZip2)
    
    # this is heuristically generated, and may not be correct
  find_package(miniupnpc CONFIG REQUIRED)
  target_link_libraries(main PRIVATE miniupnpc::miniupnpc miniupnpc::miniupnpc-private)
  
  find_package(OpenSSL REQUIRED)
  target_link_libraries(main PRIVATE OpenSSL::SSL)
  target_link_libraries(main PRIVATE OpenSSL::Crypto)
  
  
  find_package(unofficial-sqlite3 CONFIG REQUIRED)
    target_link_libraries(main PRIVATE unofficial::sqlite3::sqlite3)
    
    
     find_package(ZLIB REQUIRED)
  target_link_libraries(main PRIVATE ZLIB::ZLIB)
    

add_subdirectory(GeoIP)
add_subdirectory(HashLib)
add_subdirectory(RegExp)
add_subdirectory(shareaza)
add_subdirectory(TorrentWizard)
