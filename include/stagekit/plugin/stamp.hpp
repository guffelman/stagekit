#pragma once

#include <version>

#define STAGEKIT_SDK_VERSION 15

#define STAGEKIT_TEXT_OF(value) #value
#define STAGEKIT_TEXT(value) STAGEKIT_TEXT_OF(value)

#if defined(_MSC_VER)
#ifdef _DLL
#define STAGEKIT_RUNTIME ", shared runtime"
#else
#define STAGEKIT_RUNTIME ", own runtime"
#endif
#define STAGEKIT_ABI "msvc, stl " STAGEKIT_TEXT(_ITERATOR_DEBUG_LEVEL) STAGEKIT_RUNTIME
#elif defined(_LIBCPP_VERSION)
#define STAGEKIT_ABI "itanium, libc++ " STAGEKIT_TEXT(_LIBCPP_ABI_VERSION)
#elif defined(_GLIBCXX_DEBUG)
#define STAGEKIT_ABI "itanium, libstdc++ debug"
#else
#define STAGEKIT_ABI "itanium, libstdc++ " STAGEKIT_TEXT(_GLIBCXX_USE_CXX11_ABI)
#endif

#define STAGEKIT_STAMP_MARK "stagekit-plugin-stamp:"
#define STAGEKIT_STAMP "stagekit " STAGEKIT_TEXT(STAGEKIT_SDK_VERSION) ", " STAGEKIT_ABI
