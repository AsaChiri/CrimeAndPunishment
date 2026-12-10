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

	# VoiceFiles copies voice files from the game's archives for a plugin's lines (VoiceFiles/Program.cs), with the same Mutagen.
	set(CNP_VOICE_FILES "${CMAKE_BINARY_DIR}/dotnet/bin/VoiceFiles/release/VoiceFiles.dll")
	add_custom_command(
		OUTPUT "${CNP_VOICE_FILES}"
		COMMAND "${CNP_DOTNET}" build "${CMAKE_CURRENT_LIST_DIR}/VoiceFiles/VoiceFiles.csproj" -c Release --artifacts-path "${CMAKE_BINARY_DIR}/dotnet"
			-p:SpriggitVersion=${spriggit} --nologo -v quiet
		DEPENDS "${CMAKE_CURRENT_LIST_DIR}/VoiceFiles/VoiceFiles.csproj" "${CMAKE_CURRENT_LIST_DIR}/VoiceFiles/Program.cs" "${CNP_DOTNET_TOOLS}"
		COMMENT "Building VoiceFiles"
		VERBATIM)
	add_custom_target(cnp_voice_files DEPENDS "${CNP_VOICE_FILES}")
else()
	message(WARNING "The .NET SDK isn't found: the plugins aren't built")
endif()

# cnp_mod_plugin(<mod> <folder> <file>): builds the plugin <file>, such as CrimeAndPunishment.esm, from its Spriggit text in <folder> into the
# current binary folder with its SEQ file and, if it is localized, its strings files (Strings.cmake), and installs them as the mod's.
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
		COMMAND "${CMAKE_COMMAND}" -E rm -rf "${CMAKE_CURRENT_BINARY_DIR}/Strings"
		COMMAND "${CNP_DOTNET}" tool run spriggit deserialize -i "${folder}" -o "${plugin}"
		COMMAND "${CMAKE_COMMAND}" "-DPLUGIN=${plugin}" -P "${PROJECT_SOURCE_DIR}/cmake/Strings.cmake"
		COMMAND "${CNP_DOTNET}" "${CNP_SEQ_FILE}" "${plugin}" "${seq}"
		DEPENDS ${records} "${CNP_DOTNET_TOOLS}" "${CNP_SEQ_FILE}" "${PROJECT_SOURCE_DIR}/cmake/Strings.cmake"
		WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
		COMMENT "Building ${file} from its text"
		VERBATIM)
	add_custom_target(${mod}_plugin ALL DEPENDS "${plugin}")
	add_dependencies(${mod}_plugin cnp_dotnet_tools cnp_seq_file)
	install(FILES "${plugin}" DESTINATION . COMPONENT ${mod})
	install(FILES "${seq}" DESTINATION SEQ COMPONENT ${mod} OPTIONAL)
	install(DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Strings" DESTINATION . COMPONENT ${mod} OPTIONAL)
	set_property(GLOBAL APPEND PROPERTY CNP_MOD_TARGETS ${mod}_plugin)
endfunction()

# cnp_mod_voices(<mod> <file> <voices>): copies the voice files that <voices>, a JSON file of the mod, gives the lines of its plugin <file> from the
# archives of the game in CNP_SKYRIM_DIR into the current binary folder, and installs them as the mod's. The repository holds no copies: the build
# makes them from the game. Without the game, they aren't made.
function(cnp_mod_voices mod file voices)
	if(NOT CNP_DOTNET OR NOT CNP_SKYRIM_DIR)
		return()
	endif()
	cmake_path(ABSOLUTE_PATH voices NORMALIZE)
	set(plugin "${CMAKE_CURRENT_BINARY_DIR}/${file}")
	set(stamp "${CMAKE_CURRENT_BINARY_DIR}/${file}.voices")
	add_custom_command(
		OUTPUT "${stamp}"
		COMMAND "${CNP_DOTNET}" "${CNP_VOICE_FILES}" "${plugin}" "${voices}" "${CNP_SKYRIM_DIR}/Data" "${CMAKE_CURRENT_BINARY_DIR}"
		COMMAND "${CMAKE_COMMAND}" -E touch "${stamp}"
		DEPENDS "${plugin}" "${voices}" "${CNP_VOICE_FILES}"
		COMMENT "Copying the voice files of ${file}'s lines from the game"
		VERBATIM)
	add_custom_target(${mod}_voices ALL DEPENDS "${stamp}")
	add_dependencies(${mod}_voices ${mod}_plugin cnp_voice_files)
	install(DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Sound" DESTINATION . COMPONENT ${mod})
	set_property(GLOBAL APPEND PROPERTY CNP_MOD_TARGETS ${mod}_voices)
endfunction()
