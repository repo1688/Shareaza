cmake_minimum_required(VERSION 3.20)

project(HashLib LANGUAGES CXX)

add_library(HashLib STATIC
    ED2K.cpp
    ED2K.h
    HashLib.cpp
    HashLib.h
    MD4.cpp
    MD4.h
    MD5.cpp
    MD5.h
    SHA.cpp
    SHA.h
    TigerTree.cpp
    TigerTree.h
    Utility.hpp
    stdafx.cpp
    stdafx.h
)

target_precompile_headers(HashLib PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/stdafx.h"
)

target_include_directories(HashLib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_definitions(HashLib
    PUBLIC
        HASHLIB_STATICLIB
    PRIVATE
        _SCL_SECURE_NO_WARNINGS
)
