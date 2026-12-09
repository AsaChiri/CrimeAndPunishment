# Plugins, built from their Spriggit text with the Spriggit CLI, a .NET tool of this repository (.config/dotnet-tools.json), which needs the .NET
# SDK. Without it the plugins aren't built.
find_program(CNP_DOTNET dotnet)
if(CNP_DOTNET)
	set(CNP_DOTNET_TOOLS "${CMAKE_BINARY_DIR}/dotnet-tools.restored")
	add_custom_command(
		OUTPUT "${CNP_DOTNET_TOOLS}"
		COMMAND "${CNP_DOTNET}" tool restore
		COMMAND "${CMAKE_COMMAND}" -E touch "${CNP_DOTNET_TOOLS}"
		DEPENDS "${PROJECT_SOURCE_DIR}/.config/dotnet-tools.json"
		WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
		COMMENT "Restoring the .NET tools"
		VERBATIM)
	add_custom_target(cnp_dotnet_tools DEPENDS "${CNP_DOTNET_TOOLS}")

	# SeqFile writes a plugin's SEQ file (SeqFile/Program.cs) with the Mutagen of the Spriggit tool.
	file(READ "${PROJECT_SOURCE_DIR}/.config/dotnet-tools.json" tools)
	string(JSON spriggit GET "${tools}" tools spriggit.cli version)
	set(CNP_SEQ_FILE "${CMAKE_BINARY_DIR}/dotnet/bin/SeqFile/release/SeqFile.dll")
	add_custom_command(
		OUTPUT "${CNP_SEQ_FILE}"
		COMMAND "${CNP_DOTNET}" build "${CMAKE_CURRENT_LIST_DIR}/SeqFile/SeqFile.csproj" -c Release --artifacts-path "${CMAKE_BINARY_DIR}/dotnet"
			-p:SpriggitVersion=${spriggit} --nologo -v quiet
		DEPENDS "${CMAKE_CURRENT_LIST_DIR}/SeqFile/SeqFile.csproj" "${CMAKE_CURRENT_LIST_DIR}/SeqFile/Program.cs" "${CNP_DOTNET_TOOLS}"
		COMMENT "Building SeqFile"
		VERBATIM)
	add_custom_target(cnp_seq_file DEPENDS "${CNP_SEQ_FILE}")
else()
	message(WARNING "The .NET SDK isn't found: the plugins aren't built")
endif()

# cnp_mod_plugin(<mod> <folder> <file>): builds the plugin <file>, such as CrimeAndPunishment.esm, from its Spriggit text in <folder> into the
# current binary folder with its SEQ file, if it has one, and installs them as the mod's.
function(cnp_mod_plugin mod folder file)
	if(NOT CNP_DOTNET)
		return()
	endif()
	cmake_path(ABSOLUTE_PATH folder NORMALIZE)
	file(GLOB_RECURSE records CONFIGURE_DEPENDS "${folder}/*")
	set(plugin "${CMAKE_CURRENT_BINARY_DIR}/${file}")
	cmake_path(GET file STEM LAST_ONLY name)
	set(seq "${CMAKE_CURRENT_BINARY_DIR}/SEQ/${name}.seq")
	add_custom_command(
		OUTPUT "${plugin}"
		COMMAND "${CNP_DOTNET}" tool run spriggit deserialize -i "${folder}" -o "${plugin}"
		COMMAND "${CNP_DOTNET}" "${CNP_SEQ_FILE}" "${plugin}" "${seq}"
		DEPENDS ${records} "${CNP_DOTNET_TOOLS}" "${CNP_SEQ_FILE}"
		WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
		COMMENT "Building ${file} from its text"
		VERBATIM)
	add_custom_target(${mod}_plugin ALL DEPENDS "${plugin}")
	add_dependencies(${mod}_plugin cnp_dotnet_tools cnp_seq_file)
	install(FILES "${plugin}" DESTINATION . COMPONENT ${mod})
	install(FILES "${seq}" DESTINATION SEQ COMPONENT ${mod} OPTIONAL)
	set_property(GLOBAL APPEND PROPERTY CNP_MOD_TARGETS ${mod}_plugin)
endfunction()
