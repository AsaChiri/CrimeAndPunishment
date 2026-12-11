# The game side: the core's game over CommonLibSSE-NG, hooks, Papyrus, the co-save, and CnP's menu in the game.

# Built unchanged from their repositories: Dynamic String Distributor's Creation Kit condition parser, with the helper it
# defines elsewhere, and MergeMapper's API, which the parser uses.
set(CNP_DSD "${PROJECT_SOURCE_DIR}/extern/DynamicStringDistributor")
set(CNP_MERGEMAPPER "${PROJECT_SOURCE_DIR}/extern/MergeMapper")
add_library(cnp_conditions STATIC
	"${CNP_DSD}/src/ConditionParser.cpp"
	"${CNP_DSD}/src/RE.cpp"
	"${CNP_MERGEMAPPER}/src/MergeMapperPluginAPI.cpp"
	ExternPCH.h
)
target_precompile_headers(cnp_conditions PRIVATE ExternPCH.h)
target_include_directories(cnp_conditions SYSTEM PUBLIC "${CNP_DSD}/include" "${CNP_MERGEMAPPER}/include" "${PROJECT_SOURCE_DIR}/extern/CLibUtil/include")
target_link_libraries(cnp_conditions PUBLIC CommonLibSSE::CommonLibSSE Boost::regex)
target_compile_options(cnp_conditions PRIVATE /permissive- /utf-8 /Zc:__cplusplus)
target_compile_definitions(cnp_conditions PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)

add_library(cnp_bridge STATIC
	Addresses.h
	BuiltinHandlers.cpp
	BuiltinHandlers.h
	Game.cpp
	Game.h
	Hooks.cpp
	Hooks.h
	Menu.cpp
	Menu.h
	Papyrus.cpp
	Papyrus.h
	Runtime.cpp
	Runtime.h
	Text.cpp
	Text.h
)

target_precompile_headers(cnp_bridge PRIVATE PCH.h)
target_include_directories(cnp_bridge PUBLIC "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/src" "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/include")
target_include_directories(cnp_bridge SYSTEM PRIVATE ${DETOURS_INCLUDE_DIRS})
target_link_libraries(cnp_bridge PUBLIC cnp_core cnp_engine CommonLibSSE::CommonLibSSE PRIVATE cnp_pages cnp_conditions magic_enum::magic_enum ${DETOURS_LIBRARY})
target_compile_options(cnp_bridge PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
target_compile_definitions(cnp_bridge PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
