find_package(nlohmann_json CONFIG REQUIRED)
find_package(nlohmann_json_schema_validator CONFIG REQUIRED)
find_path(EXPRTK_INCLUDE_DIRS "exprtk.hpp")
find_package(boost_algorithm CONFIG REQUIRED)

file(GLOB CNP_CORE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.h")

add_library(cnp_core STATIC ${CNP_CORE_SOURCES})
target_include_directories(cnp_core PUBLIC "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/src" "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/include")
# CLibUtil's hash and random numbers need nothing of the game.
target_include_directories(cnp_core SYSTEM PRIVATE "${EXPRTK_INCLUDE_DIRS}" "${PROJECT_SOURCE_DIR}/extern/CLibUtil/include")
target_link_libraries(cnp_core
	PUBLIC nlohmann_json::nlohmann_json
	PRIVATE nlohmann_json_schema_validator::validator Boost::algorithm magic_enum::magic_enum)
target_compile_options(cnp_core PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus /bigobj)
target_compile_definitions(cnp_core PRIVATE NOMINMAX)

cnp_embed(cnp_core kBuiltinDefinitions "${CMAKE_CURRENT_SOURCE_DIR}/data/builtin-definitions.json")
cnp_embed(cnp_core kLawSchema "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/schemas/law.schema.json")
cnp_embed(cnp_core kDefinitionsSchema "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/schemas/definitions.schema.json")
