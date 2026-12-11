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
	# The linker writes the resources' object in TMP, and the PDB keeps its path: a folder of the build, not the user's.
	set(link_temp "${CMAKE_BINARY_DIR}/link-temp")
	file(MAKE_DIRECTORY "${link_temp}")
	set(CMAKE_CXX_LINKER_LAUNCHER "${CMAKE_COMMAND}" -E env "TMP=${link_temp}" "TEMP=${link_temp}")
endif()

include(cmake/Embed.cmake)
# Each mod, with its scripts and plugin, and the deploy and package targets.
include(cmake/Mods.cmake)
include(cmake/Papyrus.cmake)
include(cmake/Spriggit.cmake)

# Enum names, in the core and on the game side.
find_package(magic_enum CONFIG REQUIRED)

# CommonLibSSE-NG, built from source for the SE and AE runtimes: one DLL takes each runtime's Address Library IDs.
set(ENABLE_SKYRIM_SE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_AE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_VR OFF CACHE BOOL "" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(SKSE_SUPPORT_PATCH_SAFETY OFF CACHE BOOL "" FORCE)
set(COMMONLIB_ENABLE_IPO OFF CACHE BOOL "" FORCE)
add_subdirectory(extern/CommonLibSSE-NG EXCLUDE_FROM_ALL SYSTEM)
include(extern/CommonLibSSE-NG/cmake/CommonLibSSE.cmake)

# Microsoft Detours, for the hooks; the vcpkg port has no CMake package.
find_path(DETOURS_INCLUDE_DIRS "detours/detours.h" REQUIRED)
find_library(DETOURS_LIBRARY detours REQUIRED)

# Boost.Regex, for the condition parser built from extern/DynamicStringDistributor.
find_package(boost_regex CONFIG REQUIRED)

add_subdirectory(engine)

# CnP, the CnP Starter Pack and the example mods, each a mod of its own.
add_subdirectory(CrimeAndPunishment)
add_subdirectory(mods/VanillaReports)
add_subdirectory(mods/VanillaScenes)
add_subdirectory(mods/VanillaLaw)
add_subdirectory(mods/ExampleVigilants)
add_subdirectory(mods/ExampleHunters)
add_subdirectory(mods/ExampleAmbush)
add_subdirectory(mods/ExampleWar)
add_subdirectory(mods/ExampleMagistrate)
add_subdirectory(mods/ExampleCpp)

if(CNP_BUILD_TESTS)
	enable_testing()
	add_subdirectory(tests)
endif()

cnp_add_deploy()
cnp_add_package()
