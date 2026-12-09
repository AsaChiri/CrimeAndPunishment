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
cnp_mod_scripts(CnPGameTests papyrus IMPORTS "${CNP_SKSE_SCRIPT_SOURCES}" "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/papyrus")
cnp_mod_plugin(CnPGameTests plugin CnPGameTests.esp)
install(DIRECTORY SKSE DESTINATION . COMPONENT CnPGameTests)

# The script that runs the tests in Mod Organizer 2 with the Skyrim Test Framework's launcher, once it has built and deployed: game-tests.ps1 in this binary
# folder, with the paths of this machine, which a CMakeUserPresets.json sets (README, Building).
set(CNP_MO2 "" CACHE FILEPATH "ModOrganizer.exe, which the in-game tests run in")
set(CNP_MO2_INSTANCE "Skyrim Special Edition" CACHE STRING "Mod Organizer 2's instance, unless it is portable")
set(CNP_GAME_TEST_PROFILE "CnP Tests" CACHE STRING "The profile the in-game tests run in, made from the profile Default when it is missing")
set(CNP_GAME_TEST_MODS "" CACHE STRING
	"The mods besides CnP's that the in-game tests enable, a list, such as SKSE's scripts and Address Library; none: those of the profile Default")
set(CNP_MO2_PLUGINS_OFF "" CACHE STRING "Mod Organizer 2's plugins turned off while the tests run, a list")

# cnp_powershell_list(<variable> <item>...): the items as a PowerShell list of single-quoted strings.
function(cnp_powershell_list variable)
	set(quoted "")
	foreach(item IN LISTS ARGN)
		string(REPLACE "'" "''" item "${item}")
		list(APPEND quoted "'${item}'")
	endforeach()
	list(JOIN quoted ", " quoted)
	set(${variable} "${quoted}" PARENT_SCOPE)
endfunction()

if(CNP_MO2 AND CNP_DEPLOY_DIR)
	# The Visual Studio of this build, whose environment the script enters to build.
	string(REGEX MATCH "^(.*)/VC/Tools/MSVC/([0-9.]+)/" CNP_VS "${CMAKE_CXX_COMPILER}")
	set(CNP_VS_DIR "${CMAKE_MATCH_1}")
	set(CNP_MSVC_VERSION "${CMAKE_MATCH_2}")
	cnp_mod_folder(CNP_GAME_TEST_MOD CnPGameTests)
	cnp_powershell_list(CNP_MO2_PLUGINS_OFF_LIST ${CNP_MO2_PLUGINS_OFF})
	# The tests' load order: CnP's mods and the machine's list.
	if(CNP_GAME_TEST_MODS)
		get_property(mods GLOBAL PROPERTY CNP_MODS)
		list(REMOVE_ITEM mods CnPGameTests)
		set(folders "")
		foreach(mod IN LISTS mods)
			cnp_mod_folder(folder ${mod})
			list(APPEND folders "${folder}")
		endforeach()
		cnp_powershell_list(CNP_GAME_TEST_MODS_LIST ${folders} ${CNP_GAME_TEST_MODS})
	endif()
	configure_file(game-tests.ps1.in game-tests.ps1 @ONLY)
endif()
