add_commonlibsse_plugin(CrimeAndPunishment
	NAME "Crime and Punishment"
	AUTHOR "Crime and Punishment contributors"
	USE_ADDRESS_LIBRARY
	SOURCES
		main.cpp
)

target_precompile_headers(CrimeAndPunishment PRIVATE PCH.h)
target_link_libraries(CrimeAndPunishment PRIVATE cnp_bridge)
target_compile_options(CrimeAndPunishment PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
