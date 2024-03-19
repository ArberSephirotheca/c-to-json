cmake_minimum_required(VERSION 3.10)

project(c-to-json)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/bin/)

execute_process (
    COMMAND bash -c "clang++ -E -x c++ - -v < /dev/null 2>&1 | grep \"lib/clang\" | awk '{{print $1}}' | grep include"
    OUTPUT_VARIABLE clangBuiltInIncludePath
)

file(WRITE "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/builtInInclude.path" "${clangBuiltInIncludePath}")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/cmake")
add_subdirectory(src)

# Add executable targets for c-to-json and cu-to-json
#add_executable(c-to-json src/CToJSON.cpp)

# Specify the location for installed binaries
install(TARGETS c-to-json
    RUNTIME DESTINATION bin
)

install(PROGRAMS src/cu-to-json
    DESTINATION bin
)

install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/dist-include/ DESTINATION /usr/local/share/c-to-json/include USE_SOURCE_PERMISSIONS)

# Set CPack configuration
# TODO: write a script to automate this
set(CPACK_PACKAGE_NAME c-to-json)
set(CPACK_PACKAGE_VERSION_MAJOR "2024")
set(CPACK_PACKAGE_VERSION_MINOR "03")
set(CPACK_PACKAGE_VERSION_PATCH "02")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Your Name <your@email.com>")
set(CPACK_PACKAGE_DESCRIPTION "Sample Description")
set(CPACK_PACKAGE_VENDOR "UMASS BOSTON")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
set(CPACK_RESOURCE_FILE_README "${CMAKE_CURRENT_SOURCE_DIR}/README.md")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)

# Include CPack configuration
include(CPack)

