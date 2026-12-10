# CnP Example - Cpp: a DLL that uses CnP's C++ API (docs/design/05 §6). It reports raising a hold's dead, gives the law an expression function,
# and listens for the sentences the player accepts.
add_commonlibsse_plugin(CnPExampleCpp
	NAME "CnP Example - Cpp"
	AUTHOR "Crime and Punishment contributors"
	USE_ADDRESS_LIBRARY
	SOURCES src/main.cpp
)

target_precompile_headers(CnPExampleCpp PRIVATE src/PCH.h)
target_include_directories(CnPExampleCpp PRIVATE src "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/include")
target_compile_options(CnPExampleCpp PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)

cnp_mod(ExampleCpp FOLDER "CnP Example - Cpp" DLL CnPExampleCpp)
install(DIRECTORY SKSE DESTINATION . COMPONENT ExampleCpp)
