cmake_minimum_required(VERSION 2.9)

find_package(LLVM REQUIRED)
find_package(LibClang REQUIRED)
find_package(Clang REQUIRED)

find_package(PkgConfig)
pkg_check_modules(ZSTD libzstd)
#set(CMAKE_CXX_FLAGS "-Wall -g3 -O0 -fno-rtti ${LLVM_COMPILE_FLAGS}")

include_directories(${LLVM_INCLUDE_DIRS})
include_directories(${CLANG_INCLUDE_DIRS})


set(APP_SRC
  CToJSON.cpp
  JSONNodeDumper.cpp
)

# remove trailing whitespaces
string(STRIP ${LLVM_LDFLAGS} LLVM_LDFLAGS)

add_executable(c-to-json ${APP_SRC})
target_link_libraries(c-to-json ${CLANG_LIBS} ${LLVM_LIBS_CORE} ${LLVM_LDFLAGS})

