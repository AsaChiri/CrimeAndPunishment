# CnP Starter Pack - Vanilla Guard Scenes: the guards' encounters and presenter (docs/design/03 §5.2), a plugin, its scripts and definitions.
cnp_mod(VanillaGuardScenes FOLDER "CnP Starter Pack - Vanilla Guard Scenes")
cnp_mod_plugin(VanillaGuardScenes plugin VanillaGuardScenes.esp)
# Its scripts call CnP's Papyrus API, and SKSE's.
cnp_mod_scripts(VanillaGuardScenes Source/Scripts IMPORTS "${CNP_SKSE_SCRIPT_SOURCES}" "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/papyrus")
install(DIRECTORY SKSE Source DESTINATION . COMPONENT VanillaGuardScenes)
