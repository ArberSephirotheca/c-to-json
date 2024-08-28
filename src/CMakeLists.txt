cmake_minimum_required(VERSION 3.10)

find_package(LLVM REQUIRED)
find_package(LibClang REQUIRED)
find_package(Clang REQUIRED)
find_package(ZLIB REQUIRED)
find_package(Curses REQUIRED)
find_package(ZSTD REQUIRED)

include_directories(${LLVM_INCLUDE_DIRS})
include_directories(${CLANG_INCLUDE_DIRS})


set(APP_SRC
  CToJSON.cpp
  JSONNodeDumper.cpp
)

# remove trailing whitespaces
string(STRIP ${LLVM_LDFLAGS} LLVM_LDFLAGS)

add_executable(c-to-json ${APP_SRC})
target_link_libraries(c-to-json
  ${CLANG_LIBS}
  ${LLVM_LIBS_CORE}
  ${LLVM_LDFLAGS}
  ${ZSTD_LDFLAGS}
  ${ZLIB_LIBRARIES}
  ${CURSES_LIBRARIES}
  ${ZSTD_LIBRARY})

