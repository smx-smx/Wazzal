cmake_minimum_required(VERSION 3.15)
project(Wazzal LANGUAGES CXX)

if(WIN32)
    enable_language(RC)

    set(WAZZAL_SOURCES
        Stars.cpp
        func.cpp
        dsutil.cpp
        dxutil.cpp
        StdAfx.cpp
        Stars.rc
    )

    add_executable(Wazzal WIN32 ${WAZZAL_SOURCES})
    target_compile_definitions(Wazzal PRIVATE WIN32 _WINDOWS)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
    pkg_check_modules(MPG123 REQUIRED IMPORTED_TARGET libmpg123)
    find_package(OpenGL REQUIRED)

    set(WAZZAL_SOURCES
        Stars.cpp
        func.cpp
        StdAfx.cpp
        platform/platform_sdl.cpp
        platform/d3d9_gl.cpp
        platform/dinput_sdl.cpp
        platform/audio_sdl.cpp
    )

    add_executable(Wazzal ${WAZZAL_SOURCES})
endif()

target_include_directories(Wazzal PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

set_target_properties(Wazzal PROPERTIES
    CXX_STANDARD 98
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS ON
    OUTPUT_NAME "Wazzal"
)

if(WIN32)
    if(MSVC)
        # The Microsoft toolchain needs a DirectX SDK for the legacy dxerr8 header.
        # Point DXSDK_DIR at a DirectX 8.1 SDK installation to use MSVC.
        if(DEFINED ENV{DXSDK_DIR} AND EXISTS "$ENV{DXSDK_DIR}/Include/dxerr8.h")
            target_include_directories(Wazzal PRIVATE "$ENV{DXSDK_DIR}/Include")
            target_link_directories(Wazzal PRIVATE "$ENV{DXSDK_DIR}/Lib/x86")
        else()
            message(FATAL_ERROR
                "MSVC requires a DirectX 8.1 SDK for dxerr8.h. "
                "Either install it and set DXSDK_DIR, or build with MinGW-w64 i686.")
        endif()
        target_compile_options(Wazzal PRIVATE /EHsc /wd4996 /source-charset:utf-8 /execution-charset:.1252)
        target_link_libraries(Wazzal PRIVATE d3d9.lib d3dx9.lib dxguid.lib dinput8.lib dsound.lib
            strmiids.lib quartz.lib ole32.lib winmm.lib)
    else()
        target_compile_options(Wazzal PRIVATE -fpermissive -Wno-write-strings -finput-charset=UTF-8 -fexec-charset=CP1252)
        target_link_options(Wazzal PRIVATE -static -static-libgcc -static-libstdc++)
        target_link_libraries(Wazzal PRIVATE
            d3d9 d3dx9 dxguid dxerr8 dinput8 dsound strmiids quartz ole32 winmm uuid)
    endif()
else()
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU")
        target_compile_options(Wazzal PRIVATE
            -fpermissive
            -Wno-write-strings
            -finput-charset=UTF-8
            -fexec-charset=CP1252
        )
    else()
        message(FATAL_ERROR
            "Building Wazzal on Linux requires GCC (for -fexec-charset=CP1252). "
            "Configure with -DCMAKE_CXX_COMPILER=g++.")
    endif()
    target_link_libraries(Wazzal PRIVATE
        PkgConfig::SDL2
        PkgConfig::MPG123
        OpenGL::GL
        m
    )
endif()

install(TARGETS Wazzal RUNTIME DESTINATION .)
