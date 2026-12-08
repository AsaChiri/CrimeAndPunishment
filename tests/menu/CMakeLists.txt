# The menu tests: CnP's pages drawn off the game as SKSE Menu Framework draws them, and driven with Dear ImGui Test Engine
# (docs/design/06 §3). The pages find ImGui by name in the DLL named SKSEMenuFramework; here that is a stand-in built from Dear ImGui
# and cimgui at the framework's version (1.90.8, docking), with the test engine at the same version.
set(CNP_CIMGUI "${PROJECT_SOURCE_DIR}/extern/cimgui")
set(CNP_IMGUI "${CNP_CIMGUI}/imgui")
set(CNP_TEST_ENGINE "${PROJECT_SOURCE_DIR}/extern/imgui_test_engine")

add_library(cnp_menu_framework SHARED
	"${CNP_IMGUI}/imgui.cpp"
	"${CNP_IMGUI}/imgui_demo.cpp"
	"${CNP_IMGUI}/imgui_draw.cpp"
	"${CNP_IMGUI}/imgui_tables.cpp"
	"${CNP_IMGUI}/imgui_widgets.cpp"
	"${CNP_IMGUI}/backends/imgui_impl_dx11.cpp"
	"${CNP_CIMGUI}/cimgui.cpp"
	"${CNP_TEST_ENGINE}/imgui_test_engine/imgui_capture_tool.cpp"
	"${CNP_TEST_ENGINE}/imgui_test_engine/imgui_te_context.cpp"
	"${CNP_TEST_ENGINE}/imgui_test_engine/imgui_te_coroutine.cpp"
	"${CNP_TEST_ENGINE}/imgui_test_engine/imgui_te_engine.cpp"
	"${CNP_TEST_ENGINE}/imgui_test_engine/imgui_te_exporters.cpp"
	"${CNP_TEST_ENGINE}/imgui_test_engine/imgui_te_perftool.cpp"
	"${CNP_TEST_ENGINE}/imgui_test_engine/imgui_te_ui.cpp"
	"${CNP_TEST_ENGINE}/imgui_test_engine/imgui_te_utils.cpp"
	framework/cnp_imconfig.h
	framework/Framework.cpp
	framework/Framework.h)
set_target_properties(cnp_menu_framework PROPERTIES OUTPUT_NAME SKSEMenuFramework)
target_include_directories(cnp_menu_framework SYSTEM PUBLIC "${CNP_IMGUI}" "${CNP_TEST_ENGINE}")
target_include_directories(cnp_menu_framework PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/framework")
target_compile_definitions(cnp_menu_framework PUBLIC IMGUI_USER_CONFIG="cnp_imconfig.h" PRIVATE CNP_MENU_FRAMEWORK _CRT_SECURE_NO_WARNINGS)
target_compile_options(cnp_menu_framework PRIVATE /utf-8 /Zc:__cplusplus)
target_link_libraries(cnp_menu_framework PRIVATE d3d11 d3dcompiler)

find_package(Catch2 3 CONFIG REQUIRED)

file(GLOB CNP_MENU_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h")
add_executable(cnp_menu_tests ${CNP_MENU_TEST_SOURCES})
# The unit tests' world: the core with the Starter Pack's definitions, and CnP's menu over its API.
target_include_directories(cnp_menu_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests/unit")
target_link_libraries(cnp_menu_tests PRIVATE cnp_core cnp_pages cnp_menu_framework d3d11 Catch2::Catch2WithMain)
target_compile_options(cnp_menu_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus /bigobj)
target_compile_definitions(cnp_menu_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN CNP_SOURCE_DIR="${PROJECT_SOURCE_DIR}")

include(Catch)
catch_discover_tests(cnp_menu_tests WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}" PROPERTIES LABELS menu)
