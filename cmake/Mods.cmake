# The mods this repository builds, each an install component of its own: `cmake --install <build> --component <mod> --prefix <folder>` lays
# the mod out in <folder> as it is installed in the game's Data folder. The deploy target installs each into its folder of Mod Organizer 2's
# mods folder, CNP_DEPLOY_DIR, which a CMakeUserPresets.json sets (README, Building).
set(CNP_DEPLOY_DIR "" CACHE PATH "Mod Organizer 2's mods folder, into which the deploy target installs each mod")

# cnp_mod(<mod> FOLDER <name> [DLL <target>]): the mod <mod>, deployed into the folder <name>. DLL installs an SKSE plugin with its PDB.
function(cnp_mod mod)
	cmake_parse_arguments(PARSE_ARGV 1 ARG "" "FOLDER;DLL" "")
	set_property(GLOBAL APPEND PROPERTY CNP_MODS ${mod})
	set_property(GLOBAL PROPERTY CNP_MOD_FOLDER_${mod} "${ARG_FOLDER}")
	if(ARG_DLL)
		install(FILES "$<TARGET_FILE:${ARG_DLL}>" "$<TARGET_PDB_FILE:${ARG_DLL}>" DESTINATION SKSE/Plugins COMPONENT ${mod})
		set_property(GLOBAL APPEND PROPERTY CNP_MOD_TARGETS ${ARG_DLL})
	endif()
endfunction()

# cnp_mod_folder(<variable> <mod>): the folder <mod> is deployed into.
function(cnp_mod_folder variable mod)
	get_property(folder GLOBAL PROPERTY CNP_MOD_FOLDER_${mod})
	set(${variable} "${folder}" PARENT_SCOPE)
endfunction()

# cnp_add_deploy(): the target deploy, which builds every mod and deploys it with Deploy.cmake, once every mod is declared.
function(cnp_add_deploy)
	if(NOT CNP_DEPLOY_DIR)
		return()
	endif()
	if(NOT CNP_PAPYRUS_COMPILER OR NOT CNP_DOTNET)
		message(FATAL_ERROR "Deploying needs the scripts and the plugins built: CNP_SKYRIM_DIR and the .NET SDK")
	endif()
	get_property(mods GLOBAL PROPERTY CNP_MODS)
	set(settings "set(CNP_BUILD \"${CMAKE_BINARY_DIR}\")\nset(CNP_DEPLOY_DIR \"${CNP_DEPLOY_DIR}\")\n")
	# What was deployed into a folder, so that a file changed there since is noticed; shared by the build folders.
	string(APPEND settings "set(CNP_DEPLOY_RECORDS \"${PROJECT_SOURCE_DIR}/build/deploy\")\nset(CNP_MODS ${mods})\n")
	foreach(mod IN LISTS mods)
		cnp_mod_folder(folder ${mod})
		string(APPEND settings "set(CNP_MOD_FOLDER_${mod} \"${folder}\")\n")
	endforeach()
	file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/deploy.cmake" CONTENT "${settings}" @ONLY)
	add_custom_target(deploy
		COMMAND "${CMAKE_COMMAND}" "-DSETTINGS=${CMAKE_BINARY_DIR}/deploy.cmake" -P "${PROJECT_SOURCE_DIR}/cmake/Deploy.cmake"
		COMMENT "Deploying to ${CNP_DEPLOY_DIR}"
		USES_TERMINAL
		VERBATIM)
	get_property(targets GLOBAL PROPERTY CNP_MOD_TARGETS)
	add_dependencies(deploy ${targets})
endfunction()

# cnp_add_package(): the target package, which builds every mod and makes the downloads of cmake/downloads with Package.cmake, once every mod
# is declared. PexNames (PexNames/Program.cs) clears the names a compiled script keeps.
function(cnp_add_package)
	if(NOT CNP_PAPYRUS_COMPILER OR NOT CNP_DOTNET)
		return()
	endif()
	set(pex_names "${CMAKE_BINARY_DIR}/dotnet/bin/PexNames/release/PexNames.dll")
	add_custom_command(
		OUTPUT "${pex_names}"
		COMMAND "${CNP_DOTNET}" build "${PROJECT_SOURCE_DIR}/cmake/PexNames/PexNames.csproj" -c Release --artifacts-path "${CMAKE_BINARY_DIR}/dotnet"
			--nologo -v quiet
		DEPENDS "${PROJECT_SOURCE_DIR}/cmake/PexNames/PexNames.csproj" "${PROJECT_SOURCE_DIR}/cmake/PexNames/Program.cs"
		COMMENT "Building PexNames"
		VERBATIM)
	get_property(mods GLOBAL PROPERTY CNP_MODS)
	set(settings "set(CNP_BUILD \"${CMAKE_BINARY_DIR}\")\nset(CNP_SOURCE \"${PROJECT_SOURCE_DIR}\")\nset(CNP_VERSION ${PROJECT_VERSION})\n")
	string(APPEND settings "set(CNP_DOTNET \"${CNP_DOTNET}\")\nset(CNP_PEX_NAMES \"${pex_names}\")\n")
	string(APPEND settings "set(CNP_VCPKG_SHARE \"${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share\")\nset(CNP_MODS ${mods})\n")
	# commonlib-shared, which CommonLibSSE-NG fetches and builds with it.
	include(FetchContent)
	FetchContent_GetProperties(commonlib_shared SOURCE_DIR commonlib_shared_dir)
	string(APPEND settings "set(CNP_COMMONLIB_SHARED \"${commonlib_shared_dir}\")\n")
	foreach(mod IN LISTS mods)
		cnp_mod_folder(folder ${mod})
		string(APPEND settings "set(CNP_MOD_FOLDER_${mod} \"${folder}\")\n")
	endforeach()
	file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/package.cmake" CONTENT "${settings}" @ONLY)
	add_custom_target(package
		COMMAND "${CMAKE_COMMAND}" "-DSETTINGS=${CMAKE_BINARY_DIR}/package.cmake" -P "${PROJECT_SOURCE_DIR}/cmake/Package.cmake"
		DEPENDS "${pex_names}"
		COMMENT "Making the downloads in ${CMAKE_BINARY_DIR}/package"
		USES_TERMINAL
		VERBATIM)
	get_property(targets GLOBAL PROPERTY CNP_MOD_TARGETS)
	add_dependencies(package ${targets})
endfunction()
