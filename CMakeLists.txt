cmake_minimum_required(VERSION 3.25)

project(CrimeAndPunishment VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(CNP_BUILD_TESTS "Build the core tests" ON)

# No local paths in the binaries.
if(MSVC)
	file(TO_NATIVE_PATH "${CMAKE_SOURCE_DIR}" source_dir)
	add_compile_options("/d1trimfile:${source_dir}")
	add_link_options("/PDBALTPATH:%_PDB%")
endif()

include(cmake/Embed.cmake)

# The core has no game dependency.
add_subdirectory(src/core)

# CommonLibSSE-NG, built from source for the AE runtimes only.
set(ENABLE_SKYRIM_SE OFF CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_AE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_VR OFF CACHE BOOL "" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(SKSE_SUPPORT_PATCH_SAFETY OFF CACHE BOOL "" FORCE)
set(COMMONLIB_ENABLE_IPO OFF CACHE BOOL "" FORCE)
add_subdirectory(extern/CommonLibSSE-NG EXCLUDE_FROM_ALL SYSTEM)
include(extern/CommonLibSSE-NG/cmake/CommonLibSSE.cmake)

add_subdirectory(src/plugin)

if(CNP_BUILD_TESTS)
	enable_testing()
	add_subdirectory(tests)
endif()
