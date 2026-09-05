cmake_minimum_required(VERSION 3.10)

project(c-to-json)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/bin/)
if (MSVC)
    # warning level 4
    add_compile_options(/W4)
else()
    # additional warnings
    add_compile_options(-Wswitch)
endif()

execute_process (
    COMMAND bash -c "clang++ -E -x c++ - -v < /dev/null 2>&1 | grep \"lib/clang\" | awk '{{print $1}}' | grep include"
    OUTPUT_VARIABLE clangBuiltInIncludePath
)

file(
    WRITE "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/builtInInclude.path"
    "${clangBuiltInIncludePath}"
)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/cmake")
add_subdirectory(src)


# Specify the location for installed binaries
if(EMSCRIPTEN)
    # The "executable" is a .js loader plus a sidecar .wasm (and, for the web
    # build, a .data with the preloaded headers); install(TARGETS) only knows
    # about the first. The clang resource directory has to travel with them --
    # unlike a native install, nothing else on the machine provides it.
    install(
        FILES
            ${CMAKE_BINARY_DIR}/bin/c-to-json.js
            ${CMAKE_BINARY_DIR}/bin/c-to-json.wasm
        DESTINATION bin
    )
    if(CTJ_WASM_ENV STREQUAL "node")
        install(PROGRAMS ${CMAKE_BINARY_DIR}/bin/c-to-json DESTINATION bin)
        install(DIRECTORY ${CMAKE_BINARY_DIR}/lib/clang DESTINATION lib)
    else()
        install(FILES ${CMAKE_BINARY_DIR}/bin/c-to-json.data DESTINATION bin)
    endif()
else()
    install(
        TARGETS c-to-json
        RUNTIME
        DESTINATION bin
    )
endif()

install(
    PROGRAMS src/cu-to-json
    DESTINATION bin
)

install(
    DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/dist-include/
    DESTINATION share/c-to-json/include
    USE_SOURCE_PERMISSIONS
)

# Set CPack configuration
set(CPACK_PACKAGE_NAME c-to-json)
set(CPACK_PACKAGE_VERSION_MAJOR "1")
set(CPACK_PACKAGE_VERSION_MINOR "0")
set(CPACK_PACKAGE_VERSION_PATCH "0")
set(
    CPACK_DEBIAN_PACKAGE_MAINTAINER
    "Tiago Cogumbreiro <cogumbreiro@users.sf.net>"
)
set(CPACK_PACKAGE_DESCRIPTION "C-AST serialization to JSON")
set(CPACK_PACKAGE_VENDOR "SVL")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
set(CPACK_RESOURCE_FILE_README "${CMAKE_CURRENT_SOURCE_DIR}/README.md")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)

# Include CPack configuration
include(CPack)

