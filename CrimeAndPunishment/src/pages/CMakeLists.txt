# CnP's menu pages, drawn with SKSE Menu Framework's ImGui over the menu in ui (docs/design/02 §3). Without the game, so the menu
# tests draw them as the framework does.
file(GLOB CNP_PAGES_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.h")

add_library(cnp_pages STATIC ${CNP_PAGES_SOURCES})
target_include_directories(cnp_pages PUBLIC "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/src")
target_include_directories(cnp_pages SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/extern/SKSEMenuFramework")
target_link_libraries(cnp_pages PUBLIC cnp_ui)
target_compile_options(cnp_pages PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
target_compile_definitions(cnp_pages PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING)
