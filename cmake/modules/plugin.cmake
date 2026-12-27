function(stagekit_add_plugin name)
    cmake_parse_arguments(_plugin "" "ABOUT" "SOURCES" ${ARGN})
    set(_system $<IF:$<PLATFORM_ID:Windows>,windows,$<IF:$<PLATFORM_ID:Darwin>,macos,linux>>)
    set(_folder "${CMAKE_CURRENT_BINARY_DIR}/plugins/${name}")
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
