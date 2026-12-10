# Script mode: gives the localized plugin PLUGIN a strings file of each kind for every language of the game. Spriggit
# writes those of the languages the plugin's text has; each other language gets a copy of English's, whose text is ASCII and so reads the same
# in every language's encoding.
cmake_minimum_required(VERSION 3.25)
cmake_path(GET PLUGIN PARENT_PATH folder)
cmake_path(GET PLUGIN STEM LAST_ONLY name)
set(strings "${folder}/Strings")
if(NOT EXISTS "${strings}/${name}_English.STRINGS")
	return()
endif()
foreach(language IN ITEMS Chinese French German Italian Japanese Polish Russian Spanish)
	foreach(kind IN ITEMS STRINGS DLSTRINGS ILSTRINGS)
		if(NOT EXISTS "${strings}/${name}_${language}.${kind}")
			file(COPY_FILE "${strings}/${name}_English.${kind}" "${strings}/${name}_${language}.${kind}")
		endif()
	endforeach()
endforeach()
