set(_embedded_files
    starter_project templates/starter_project.toml
    starter_room    templates/starter_room.gltf
    mod_script      templates/mod.luau
    prelude         templates/prelude.luau
    probe           templates/probe.luau
    photo           templates/photo.luau
    manifest_patch  patches/augment_manifest.patch
    apple_languages cmake/modules/apple_languages.cmake
)
while(_embedded_files)
    list(POP_FRONT _embedded_files _name _path)
    file(READ "${PROJECT_SOURCE_DIR}/${_path}" "_${_name}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/${_path}")
endwhile()
set(_embedded_source "${PROJECT_BINARY_DIR}/embedded.cpp")
configure_file(cmake/modules/embedded.cpp.in "${_embedded_source}" @ONLY)
