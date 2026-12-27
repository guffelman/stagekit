#pragma once

#include "stagekit/plugin/plugin.hpp"
#include "stagekit/plugin/stamp.hpp"

#ifdef _WIN32
#define STAGEKIT_EXPORT __declspec(dllexport)
#else
#define STAGEKIT_EXPORT __attribute__((visibility("default")))
#endif

#define STAGEKIT_PLUGIN_STAMP(text)                                \
    extern "C" {                                                   \
    extern STAGEKIT_EXPORT const char stagekit_plugin_stamp[];     \
    const char stagekit_plugin_stamp[] = STAGEKIT_STAMP_MARK text; \
    }

#define STAGEKIT_PLUGIN(Type)                                            \
    STAGEKIT_PLUGIN_STAMP(STAGEKIT_STAMP)                                \
    extern "C" STAGEKIT_EXPORT const stagekit::IPlugin* stagekit_plugin( \
        const stagekit::PluginHost& host) {                              \
        static const Type plugin(host);                                  \
        return &plugin;                                                  \
    }
