# CnP Example - Hunters: bounty hunters that the player's law can send, brought while an enforcement rule asks for them (docs/design/05 §6), a
# plugin and its scripts.
cnp_mod(ExampleHunters FOLDER "CnP Example - Hunters")
cnp_mod_plugin(ExampleHunters plugin CnPExampleHunters.esp)
# Its scripts call CnP's Papyrus API, and SKSE's.
cnp_mod_scripts(ExampleHunters Source/Scripts IMPORTS "${CNP_SKSE_SCRIPT_SOURCES}" "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/papyrus")
install(DIRECTORY Source DESTINATION . COMPONENT ExampleHunters)
