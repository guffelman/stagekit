function(stagekit_add_plugin name)
    cmake_parse_arguments(_plugin "" "ABOUT;FOLDER" "SOURCES" ${ARGN})
    set(_system $<IF:$<PLATFORM_ID:Windows>,windows,$<IF:$<PLATFORM_ID:Darwin>,macos,linux>>)
    if(NOT _plugin_FOLDER)
        set(_plugin_FOLDER "${CMAKE_CURRENT_BINARY_DIR}/plugins")
    endif()
    set(_folder "${_plugin_FOLDER}/${name}")
    add_library(${name} MODULE ${_plugin_SOURCES})
    target_link_libraries(${name} PRIVATE stagekit::stagekit)
    set_target_properties(${name} PROPERTIES
        PREFIX ""
        SUFFIX "${CMAKE_SHARED_LIBRARY_SUFFIX}"
        LIBRARY_OUTPUT_DIRECTORY "${_folder}/${_system}"
        BUILD_WITH_INSTALL_RPATH ON
        INSTALL_RPATH ""
    )
    if(_plugin_ABOUT)
        configure_file("${_plugin_ABOUT}" "${_folder}/plugin.json" COPYONLY)
    endif()
endfunction()

function(stagekit_bundle_plugin target name)
    set_target_properties(${target} PROPERTIES
        OUTPUT_NAME ${name}
        PREFIX ""
        WINDOWS_EXPORT_ALL_SYMBOLS ON
        LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}>"
        RUNTIME_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}>"
        BUILD_RPATH $<IF:$<PLATFORM_ID:Darwin>,@loader_path,$ORIGIN>
    )
    if(MINGW)
        target_link_options(${target} PRIVATE LINKER:--export-all-symbols)
    endif()
    configure_file(plugin.json "${CMAKE_BINARY_DIR}/bundled/${name}/plugin.json" @ONLY)
endfunction()
