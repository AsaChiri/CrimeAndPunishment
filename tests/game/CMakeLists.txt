# CnP Game Tests: a development plugin that runs CnP's tests in the game (docs/design/03 §7); it isn't shipped. A test is a Catch2 test case in
# any source file of src.
add_subdirectory("${PROJECT_SOURCE_DIR}/extern/SkyrimTestFramework" SkyrimTestFramework)

file(GLOB CNP_GAME_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h")
add_commonlibsse_plugin(CnPGameTests
	NAME "CnP Game Tests"
	AUTHOR "Crime and Punishment contributors"
	USE_ADDRESS_LIBRARY
	SOURCES ${CNP_GAME_TEST_SOURCES}
)

target_precompile_headers(CnPGameTests PRIVATE src/PCH.h)
target_include_directories(CnPGameTests PRIVATE src "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/include")
# The menu without its drawing, to change the law as CnP's menu does; the bridge, to test its answers from the game.
target_link_libraries(CnPGameTests PRIVATE SkyrimTestFramework cnp_ui cnp_bridge)
target_compile_options(CnPGameTests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)

# A mod of its own, enabled only in the profile the tests run in.
cnp_mod(CnPGameTests FOLDER "CnP Game Tests" DLL CnPGameTests)
if(CNP_PAPYRUS_COMPILER AND NOT EXISTS "${CNP_SKSE_SCRIPT_SOURCES}/SKSE.psc")
	message(FATAL_ERROR "SKSE's script sources aren't in '${CNP_SKSE_SCRIPT_SOURCES}': set CNP_SKSE_SCRIPT_SOURCES to Scripts/Source of SKSE's download")
endif()
cnp_mod_scripts(CnPGameTests papyrus IMPORTS "${CNP_SKSE_SCRIPT_SOURCES}")
cnp_mod_plugin(CnPGameTests plugin CnPGameTests.esp)

# The script that runs the tests in Mod Organizer 2 with the Skyrim Test Framework's launcher, once it has built and deployed: game-tests.ps1 in this binary
# folder, with the paths of this machine, which a CMakeUserPresets.json sets (README, Building).
set(CNP_MO2 "" CACHE FILEPATH "ModOrganizer.exe, which the in-game tests run in")
set(CNP_MO2_INSTANCE "Skyrim Special Edition" CACHE STRING "Mod Organizer 2's instance, unless it is portable")
set(CNP_GAME_TEST_PROFILE "CnP Tests" CACHE STRING "The profile the in-game tests run in, made from the profile Default when it is missing")
set(CNP_MO2_PLUGINS_OFF "" CACHE STRING "Mod Organizer 2's plugins turned off while the tests run, a list")
if(CNP_MO2 AND CNP_DEPLOY_DIR)
	# The Visual Studio of this build, whose environment the script enters to build.
	string(REGEX MATCH "^(.*)/VC/Tools/MSVC/([0-9.]+)/" CNP_VS "${CMAKE_CXX_COMPILER}")
	set(CNP_VS_DIR "${CMAKE_MATCH_1}")
	set(CNP_MSVC_VERSION "${CMAKE_MATCH_2}")
	cnp_mod_folder(CNP_GAME_TEST_MOD CnPGameTests)
	list(TRANSFORM CNP_MO2_PLUGINS_OFF PREPEND "'" OUTPUT_VARIABLE CNP_MO2_PLUGINS_OFF_LIST)
	list(TRANSFORM CNP_MO2_PLUGINS_OFF_LIST APPEND "'")
	list(JOIN CNP_MO2_PLUGINS_OFF_LIST ", " CNP_MO2_PLUGINS_OFF_LIST)
	configure_file(game-tests.ps1.in game-tests.ps1 @ONLY)
endif()
