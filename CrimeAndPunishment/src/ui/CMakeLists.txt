# CnP's menu without its drawing: what they show and what they send, over the public API (docs/design/02 §3). It has
# no game dependency, so it can be unit tested.
find_package(nlohmann_json CONFIG REQUIRED)
find_package(yaml-cpp CONFIG REQUIRED)

file(GLOB CNP_UI_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.h")

add_library(cnp_ui STATIC ${CNP_UI_SOURCES})
target_include_directories(cnp_ui PUBLIC "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/src" "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/include")
target_link_libraries(cnp_ui PUBLIC nlohmann_json::nlohmann_json PRIVATE yaml-cpp::yaml-cpp)
target_compile_options(cnp_ui PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
target_compile_definitions(cnp_ui PRIVATE NOMINMAX)

# The menu shows every part of the law by its schema.
cnp_embed(cnp_ui kUiLawSchema "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/schemas/law.schema.json")
# The Debug page offers the console command's commands, from its file (02 §10).
cnp_embed(cnp_ui kConsoleCommands "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/SKSE/CustomConsole/CrimeAndPunishment.yaml")
