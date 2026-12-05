cmake_minimum_required(VERSION 3.20)

project(RegExp LANGUAGES CXX)

add_library(RegExp STATIC
    RegExp.cpp
    RegExp.h
    Resource.h
    stdafx.cpp
    stdafx.h
    targetver.h
)

target_precompile_headers(RegExp PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/stdafx.h"
)

target_include_directories(RegExp PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_definitions(RegExp
    PUBLIC
        REGEXP_STATICLIB
        UNICODE
        _UNICODE
)
