file(TO_CMAKE_PATH "$ENV{VCINSTALLDIR}" CNP_VC_DIR)
find_program(CNP_CLANG_FORMAT_EXE clang-format HINTS "${CNP_VC_DIR}/Tools/Llvm/x64/bin")
find_program(CNP_CLANG_TIDY_EXE clang-tidy HINTS "${CNP_VC_DIR}/Tools/Llvm/x64/bin")
find_program(CNP_NODE_EXE node)
find_program(CNP_NPM_EXE NAMES npm.cmd npm)

file(GLOB CNP_CXX_FILES CONFIGURE_DEPENDS
	"${PROJECT_SOURCE_DIR}/CrimeAndPunishment/src/*/*.cpp" "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/src/*/*.h"
	"${PROJECT_SOURCE_DIR}/CrimeAndPunishment/include/CnP/*.h"
	"${PROJECT_SOURCE_DIR}/mods/*/src/*.cpp" "${PROJECT_SOURCE_DIR}/mods/*/src/*.h"
	"${PROJECT_SOURCE_DIR}/tests/unit/*.cpp" "${PROJECT_SOURCE_DIR}/tests/unit/*.h"
	"${PROJECT_SOURCE_DIR}/tests/menu/*/*.cpp" "${PROJECT_SOURCE_DIR}/tests/menu/*/*.h")
file(GLOB_RECURSE CNP_GAME_TEST_CXX_FILES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/tests/game/*.cpp" "${PROJECT_SOURCE_DIR}/tests/game/*.h")
list(APPEND CNP_CXX_FILES ${CNP_GAME_TEST_CXX_FILES})
if(CNP_CLANG_FORMAT_EXE)
	add_test(NAME lint.format COMMAND "${CNP_CLANG_FORMAT_EXE}" --dry-run --Werror ${CNP_CXX_FILES})
	set_tests_properties(lint.format PROPERTIES LABELS lint)
	add_custom_target(format COMMAND "${CNP_CLANG_FORMAT_EXE}" -i ${CNP_CXX_FILES} VERBATIM)
else()
	message(WARNING "clang-format not found: lint.format doesn't run")
endif()

if(CNP_NODE_EXE)
	add_test(NAME lint.text COMMAND "${CNP_NODE_EXE}" "${CMAKE_CURRENT_SOURCE_DIR}/check-text.mjs" "${PROJECT_SOURCE_DIR}")
	add_test(NAME lint.papyrus COMMAND "${CNP_NODE_EXE}" "${CMAKE_CURRENT_SOURCE_DIR}/check-papyrus.mjs" "${PROJECT_SOURCE_DIR}")
	set_tests_properties(lint.text lint.papyrus PROPERTIES LABELS lint)
else()
	message(WARNING "Node.js not found: the lint tests other than lint.format don't run")
endif()

if(CNP_NODE_EXE AND CNP_CLANG_TIDY_EXE)
	set_target_properties(cnp_core cnp_ui cnp_tests PROPERTIES EXPORT_COMPILE_COMMANDS ON)
	add_test(NAME lint.tidy
		COMMAND "${CNP_NODE_EXE}" "${CMAKE_CURRENT_SOURCE_DIR}/check-tidy.mjs" "${CNP_CLANG_TIDY_EXE}" "${CMAKE_BINARY_DIR}" "${PROJECT_SOURCE_DIR}")
	set_tests_properties(lint.tidy PROPERTIES LABELS lint)
elseif(CNP_NODE_EXE)
	message(WARNING "clang-tidy not found: lint.tidy doesn't run")
endif()

if(CNP_NODE_EXE AND CNP_NPM_EXE)
	configure_file(package.json package.json COPYONLY)
	configure_file(package-lock.json package-lock.json COPYONLY)
	add_test(NAME lint.packages
		COMMAND "${CNP_NPM_EXE}" ci --prefer-offline --no-audit --no-fund --loglevel=error
		WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
	add_test(NAME lint.links
		COMMAND "${CNP_NODE_EXE}" node_modules/remark-cli/cli.js --no-config --no-ignore --quiet --frail --no-stdout
			--use "remark-validate-links=repository:false,root:'${PROJECT_SOURCE_DIR}'"
			"${PROJECT_SOURCE_DIR}/docs" "${PROJECT_SOURCE_DIR}/README.md" "${PROJECT_SOURCE_DIR}/README.zh-CN.md" "${PROJECT_SOURCE_DIR}/CONTRIBUTING.md"
		WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
	# Next to the packages, so that it finds them.
	configure_file(check-console.mjs check-console.mjs COPYONLY)
	add_test(NAME lint.console
		COMMAND "${CNP_NODE_EXE}" check-console.mjs "${PROJECT_SOURCE_DIR}"
		WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
	configure_file(check-translations.mjs check-translations.mjs COPYONLY)
	add_test(NAME lint.translations
		COMMAND "${CNP_NODE_EXE}" check-translations.mjs "${PROJECT_SOURCE_DIR}"
		WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
	set_tests_properties(lint.packages PROPERTIES LABELS lint FIXTURES_SETUP lint_packages)
	set_tests_properties(lint.links lint.console lint.translations PROPERTIES LABELS lint FIXTURES_REQUIRED lint_packages)
elseif(CNP_NODE_EXE)
	message(WARNING "npm not found: lint.links doesn't run")
endif()
