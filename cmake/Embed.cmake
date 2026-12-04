# cnp_embed(<target> <symbol> <file>): compiles <file> into <target> as
#   extern const std::string_view <symbol>;
# Bytes are written as a list, so the file can be of any size.
function(cnp_embed target symbol file)
	get_filename_component(file "${file}" ABSOLUTE)
	set(out "${CMAKE_CURRENT_BINARY_DIR}/embed/${symbol}.cpp")
	add_custom_command(
		OUTPUT "${out}"
		COMMAND "${CMAKE_COMMAND}" -DIN=${file} -DOUT=${out} -DSYMBOL=${symbol} -P "${CNP_EMBED_SCRIPT}"
		DEPENDS "${file}" "${CNP_EMBED_SCRIPT}"
		VERBATIM)
	target_sources(${target} PRIVATE "${out}")
endfunction()

set(CNP_EMBED_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/EmbedFile.cmake" CACHE INTERNAL "")
