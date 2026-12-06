# CnP Starter Pack - Vanilla Reports: reports the engine's crimes to CnP when the engine does (docs/design/03 §5.3).
add_commonlibsse_plugin(VanillaReports
	NAME "CnP Starter Pack - Vanilla Reports"
	AUTHOR "Crime and Punishment contributors"
	USE_ADDRESS_LIBRARY
	SOURCES
		src/main.cpp
		src/Reports.cpp
)

target_precompile_headers(VanillaReports PRIVATE src/PCH.h)
target_include_directories(VanillaReports PRIVATE src "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/include" ${DETOURS_INCLUDE_DIRS})
target_link_libraries(VanillaReports PRIVATE ${DETOURS_LIBRARY})
target_compile_options(VanillaReports PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
