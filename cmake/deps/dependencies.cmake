include(FetchContent)

FetchContent_Declare(nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    DOWNLOAD_EXTRACT_TIMESTAMP OFF
    SYSTEM
    FIND_PACKAGE_ARGS 3.11
)
FetchContent_Declare(tomlplusplus
    GIT_REPOSITORY https://github.com/marzer/tomlplusplus.git
    GIT_TAG v3.4.0
    GIT_SHALLOW ON
    SYSTEM
    FIND_PACKAGE_ARGS 3.4
)
FetchContent_Declare(stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG 21866938dc8288aec83f31bb02e655a0d3847cd7
    SYSTEM
)
FetchContent_Declare(miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG 0.11.22
    GIT_SHALLOW ON
    SOURCE_SUBDIR header-only
    SYSTEM
)
set(LUAU_BUILD_CLI OFF CACHE BOOL "" FORCE)
set(LUAU_BUILD_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(luau
    GIT_REPOSITORY https://github.com/luau-lang/luau.git
    GIT_TAG 87276f76eb6c86f977d6ca3c1dc88a9ad7d0896d
    EXCLUDE_FROM_ALL
    SYSTEM
)
set(ZLIB_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(ZLIB_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(ZLIB_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(zlib
    URL https://github.com/madler/zlib/releases/download/v1.3.2/zlib-1.3.2.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP OFF
    EXCLUDE_FROM_ALL
    SYSTEM
    OVERRIDE_FIND_PACKAGE
)
set(ZSTD_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
set(ZSTD_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(ZSTD_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ZSTD_LEGACY_SUPPORT OFF CACHE BOOL "" FORCE)
FetchContent_Declare(zstd
    URL https://github.com/facebook/zstd/releases/download/v1.5.7/zstd-1.5.7.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP OFF
    SOURCE_SUBDIR build/cmake
    EXCLUDE_FROM_ALL
    SYSTEM
)
FetchContent_MakeAvailable(nlohmann_json tomlplusplus stb miniaudio luau zlib zstd)
if(NOT TARGET ZLIB::ZLIB)
    add_library(ZLIB::ZLIB ALIAS zlibstatic)
endif()
set(ZSTD_LIBRARIES libzstd_static)
set(ZSTD_INCLUDE_DIRS "${zstd_SOURCE_DIR}/lib")
add_library(stagekit_stb INTERFACE)
target_include_directories(stagekit_stb SYSTEM INTERFACE "${stb_SOURCE_DIR}")
add_library(stagekit_miniaudio INTERFACE)
target_include_directories(stagekit_miniaudio SYSTEM INTERFACE "${miniaudio_SOURCE_DIR}")

set(SIPHON_FETCH_CONFLUENCE ON CACHE BOOL "" FORCE)
FetchContent_Declare(siphon
    GIT_REPOSITORY https://github.com/Linifadomra/Siphon.git
    GIT_TAG 9acfa9610c920d66c5926232f0455fbedd8402ba
    SYSTEM
)
FetchContent_MakeAvailable(siphon)

foreach(_target Luau.Analysis Luau.Ast Luau.Bytecode Luau.Common Luau.Compiler Luau.VM siphon gc_disc gc_dol gc_util
        zlibstatic libzstd_static)
    set_target_properties(${_target} PROPERTIES
        C_VISIBILITY_PRESET hidden
        CXX_VISIBILITY_PRESET hidden
        POSITION_INDEPENDENT_CODE ON)
endforeach()
