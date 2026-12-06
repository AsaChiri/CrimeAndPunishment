find_package(Catch2 3 CONFIG REQUIRED)

file(GLOB CNP_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.h")
add_executable(cnp_tests ${CNP_TEST_SOURCES})
target_link_libraries(cnp_tests PRIVATE cnp_core Catch2::Catch2WithMain)
target_compile_options(cnp_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus /bigobj)
target_compile_definitions(cnp_tests PRIVATE NOMINMAX CNP_SOURCE_DIR="${PROJECT_SOURCE_DIR}")

include(Catch)
catch_discover_tests(cnp_tests)

add_subdirectory(lint)

# The in-game tests: a plugin for the game, built with the rest.
add_subdirectory(game)
