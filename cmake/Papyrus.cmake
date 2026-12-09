# Papyrus scripts, compiled with the Creation Kit's Papyrus compiler against the game's script sources. Both come with the Creation Kit and
# are found through the paths of this machine, which a CMakeUserPresets.json sets (README, Building). Without them the scripts aren't built.
set(CNP_SKYRIM_DIR "" CACHE PATH "Skyrim Special Edition's folder, with the Creation Kit's Papyrus compiler")
set(CNP_PAPYRUS_SOURCES "" CACHE PATH "The game's script sources, from the Creation Kit's Scripts.zip (default: Data/Source/Scripts of CNP_SKYRIM_DIR)")
set(CNP_SKSE_SCRIPT_SOURCES "" CACHE PATH "SKSE's script sources, which the scripts that call SKSE's functions import (default: Data/Scripts/Source of CNP_SKYRIM_DIR)")
if(CNP_SKYRIM_DIR AND NOT CNP_PAPYRUS_SOURCES)
	set(CNP_PAPYRUS_SOURCES "${CNP_SKYRIM_DIR}/Data/Source/Scripts")
endif()
if(CNP_SKYRIM_DIR AND NOT CNP_SKSE_SCRIPT_SOURCES)
	set(CNP_SKSE_SCRIPT_SOURCES "${CNP_SKYRIM_DIR}/Data/Scripts/Source")
endif()

find_program(CNP_PAPYRUS_COMPILER PapyrusCompiler HINTS "${CNP_SKYRIM_DIR}/Papyrus Compiler" NO_DEFAULT_PATH)
set(CNP_PAPYRUS_FLAGS "${CNP_PAPYRUS_SOURCES}/TESV_Papyrus_Flags.flg")
if(NOT CNP_PAPYRUS_COMPILER)
	message(WARNING "The Creation Kit's Papyrus compiler isn't found (CNP_SKYRIM_DIR): the scripts aren't built")
elseif(NOT EXISTS "${CNP_PAPYRUS_FLAGS}")
	message(FATAL_ERROR "The game's script sources aren't in ${CNP_PAPYRUS_SOURCES}: extract Source/Scripts from the game's Data/Scripts.zip and set CNP_PAPYRUS_SOURCES to it")
elseif(NOT EXISTS "${CNP_SKSE_SCRIPT_SOURCES}/SKSE.psc")
	message(FATAL_ERROR "SKSE's script sources aren't in '${CNP_SKSE_SCRIPT_SOURCES}': set CNP_SKSE_SCRIPT_SOURCES to Scripts/Source of SKSE's download")
endif()

# cnp_mod_scripts(<mod> <folder> [IMPORTS <folder>...]): compiles the scripts of <folder> into Scripts of the current binary folder, against
# <folder>, IMPORTS and the game's script sources, and installs them as the mod's Scripts. A script is compiled again when it or a script it
# may import from the source tree changes.
function(cnp_mod_scripts mod folder)
	cmake_parse_arguments(PARSE_ARGV 2 ARG "" "" "IMPORTS")
	if(NOT CNP_PAPYRUS_COMPILER)
		return()
	endif()
	cmake_path(ABSOLUTE_PATH folder NORMALIZE)
	file(GLOB scripts CONFIGURE_DEPENDS "${folder}/*.psc")
	set(output "${CMAKE_CURRENT_BINARY_DIR}/Scripts")
	set(compiled "")
	foreach(script IN LISTS scripts)
		cmake_path(GET script STEM name)
		list(APPEND compiled "${output}/${name}.pex")
	endforeach()
	set(imported "")
	foreach(import IN LISTS ARG_IMPORTS)
		cmake_path(IS_PREFIX PROJECT_SOURCE_DIR "${import}" NORMALIZE in_tree)
		if(in_tree)
			file(GLOB found CONFIGURE_DEPENDS "${import}/*.psc")
			list(APPEND imported ${found})
		endif()
	endforeach()
	# The compiler separates the folders it imports from with semicolons, which CMake writes as $<SEMICOLON> in a command.
	set(imports "${folder}" ${ARG_IMPORTS} "${CNP_PAPYRUS_SOURCES}")
	list(JOIN imports "$<SEMICOLON>" imports)
	add_custom_command(
		OUTPUT ${compiled}
		COMMAND "${CNP_PAPYRUS_COMPILER}" "${folder}" -all -q "-f=${CNP_PAPYRUS_FLAGS}" "-i=${imports}" "-o=${output}"
		DEPENDS ${scripts} ${imported} "${CNP_PAPYRUS_FLAGS}"
		COMMENT "Compiling the scripts of ${mod}"
		VERBATIM)
	add_custom_target(${mod}_scripts ALL DEPENDS ${compiled})
	install(FILES ${compiled} DESTINATION Scripts COMPONENT ${mod})
	set_property(GLOBAL APPEND PROPERTY CNP_MOD_TARGETS ${mod}_scripts)
endfunction()
