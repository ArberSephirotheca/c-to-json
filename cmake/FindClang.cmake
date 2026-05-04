# Detect CLANG
if (NOT LLVM_INCLUDE_DIR OR NOT LLVM_LIB_DIR)
   message(FATAL_ERROR "No LLVM and Clang support requires LLVM")
else (NOT LLVM_INCLUDE_DIR OR NOT LLVM_LIB_DIR)

MACRO(FIND_AND_ADD_CLANG_LIB _libname_)
find_library(CLANG_${_libname_}_LIB NAMES ${_libname_} PATHS ${LLVM_LIB_DIR} ${CLANG_LIB_DIR} NO_DEFAULT_PATH)
if (CLANG_${_libname_}_LIB)
   set(CLANG_LIBS ${CLANG_LIBS} ${CLANG_${_libname_}_LIB})
else()
   message(STATUS "Could not find library: ${_libname_} in ${CLANG_LIB_DIR}")
endif(CLANG_${_libname_}_LIB)
ENDMACRO(FIND_AND_ADD_CLANG_LIB)

set(CLANG_INCLUDE_DIRS ${CLANG_INCLUDE_DIRS} ${LLVM_INCLUDE_DIR})
set(CLANG_INCLUDE_DIRS ${CLANG_INCLUDE_DIRS} ${CLANG_INCLUDE_DIR})

FIND_AND_ADD_CLANG_LIB(clangFrontend)
FIND_AND_ADD_CLANG_LIB(clangDriver)
FIND_AND_ADD_CLANG_LIB(clangSema)
FIND_AND_ADD_CLANG_LIB(clangAnalysis)
FIND_AND_ADD_CLANG_LIB(clangAST)
FIND_AND_ADD_CLANG_LIB(clangParse)
FIND_AND_ADD_CLANG_LIB(clangLex)
FIND_AND_ADD_CLANG_LIB(clangBasic)
FIND_AND_ADD_CLANG_LIB(clangEdit)
FIND_AND_ADD_CLANG_LIB(clangSerialization)
FIND_AND_ADD_CLANG_LIB(clangTooling)
FIND_AND_ADD_CLANG_LIB(clangSema)
FIND_AND_ADD_CLANG_LIB(clangSupport)
FIND_AND_ADD_CLANG_LIB(clangASTMatchers)

MESSAGE(STATUS "CLANG Version: " ${CLANG_VERSION})
if(${CLANG_VERSION_MAJOR} GREATER 17)
  FIND_AND_ADD_CLANG_LIB(clangAPINotes)
endif()

# LLVM 22 split out lifetime-safety, dependency-scanning, and the driver
# options table; LLVM 23 split further (Scalable* and UnifiedSymbolResolution).
# The split also introduces inter-library cycles; callers must wrap
# ${CLANG_LIBS} in --start-group/--end-group (see src/CMakeLists.txt).
if(${CLANG_VERSION_MAJOR} GREATER_EQUAL 22)
  FIND_AND_ADD_CLANG_LIB(clangAnalysisLifetimeSafety)
  FIND_AND_ADD_CLANG_LIB(clangDependencyScanning)
  FIND_AND_ADD_CLANG_LIB(clangOptions)
endif()
if(${CLANG_VERSION_MAJOR} GREATER_EQUAL 23)
  FIND_AND_ADD_CLANG_LIB(clangScalableStaticAnalysisFrameworkFrontend)
  FIND_AND_ADD_CLANG_LIB(clangScalableStaticAnalysisFrameworkAnalyses)
  FIND_AND_ADD_CLANG_LIB(clangScalableStaticAnalysisFrameworkTool)
  FIND_AND_ADD_CLANG_LIB(clangScalableStaticAnalysisFrameworkCore)
  FIND_AND_ADD_CLANG_LIB(clangUnifiedSymbolResolution)
endif()

MESSAGE(STATUS "Clang libs: " ${CLANG_LIBS})

if(CLANG_LIBS)
  set(CLANG_FOUND TRUE)
endif(CLANG_LIBS)

if(CLANG_FOUND)
  message(STATUS "Found Clang: ${CLANG_INCLUDE_DIRS}")
else(CLANG_FOUND)
  if(CLANG_FIND_REQUIRED)
    message(FATAL_ERROR "Could NOT find Clang")
  endif(CLANG_FIND_REQUIRED)
endif(CLANG_FOUND)

endif (NOT LLVM_INCLUDE_DIR OR NOT LLVM_LIB_DIR)
