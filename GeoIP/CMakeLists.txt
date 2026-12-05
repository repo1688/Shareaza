cmake_minimum_required(VERSION 3.20)

project(GeoIP LANGUAGES C)

add_library(GeoIP STATIC
    GeoIP.c
    GeoIP.h
    resource.h
)

target_include_directories(GeoIP PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if(MSVC)
    target_compile_definitions(GeoIP PRIVATE
        _CRT_SECURE_NO_DEPRECATE
        _WINSOCK_DEPRECATED_NO_WARNINGS
    )
endif()

if(WIN32)
    target_link_libraries(GeoIP PUBLIC ws2_32)
endif()
