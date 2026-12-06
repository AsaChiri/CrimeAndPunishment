# CnP Game Tests: a development plugin that runs CnP's tests in the game (docs/design/03 §7); it isn't shipped. A test is a Catch2 test case in
# any source file of src.
add_subdirectory("${PROJECT_SOURCE_DIR}/extern/GameTest" GameTest)

file(GLOB CNP_GAME_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h")
add_commonlibsse_plugin(CnPGameTests
	NAME "CnP Game Tests"
	AUTHOR "Crime and Punishment contributors"
	USE_ADDRESS_LIBRARY
	SOURCES ${CNP_GAME_TEST_SOURCES}
)

target_precompile_headers(CnPGameTests PRIVATE src/PCH.h)
target_include_directories(CnPGameTests PRIVATE src "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/include")
target_link_libraries(CnPGameTests PRIVATE GameTest)
target_compile_options(CnPGameTests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
