set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_PROVIDED_FORTRAN ON)

# Catch2 also runs in the game, with the Skyrim Test Framework (extern/SkyrimTestFramework), which requires it built without SEH, so that it leaves the process's exception filter alone.
if(PORT STREQUAL "catch2")
	list(APPEND VCPKG_CMAKE_CONFIGURE_OPTIONS -DCATCH_CONFIG_NO_WINDOWS_SEH=ON)
endif()
