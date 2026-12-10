# CnP Starter Pack - Vanilla Scenes: the guards', the Companions' and the bounty collector's encounters and presenters (docs/design/03 §5.2), a plugin, its scripts and definitions.
cnp_mod(VanillaScenes FOLDER "CnP Starter Pack - Vanilla Scenes")
cnp_mod_plugin(VanillaScenes plugin VanillaScenes.esp)
# The voice of the lines that say the original game's lines of a quest that never runs, copied from the game.
cnp_mod_voices(VanillaScenes VanillaScenes.esp voices.json)
# Its scripts call CnP's Papyrus API, and SKSE's.
cnp_mod_scripts(VanillaScenes Source/Scripts IMPORTS "${CNP_SKSE_SCRIPT_SOURCES}" "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/papyrus")
install(DIRECTORY SKSE Source DESTINATION . COMPONENT VanillaScenes)
