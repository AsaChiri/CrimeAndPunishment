# CnP Example - War: martial law in Whiterun during the original game's siege of the city, put back when it ends (docs/design/05 §6), a plugin
# and its scripts.
cnp_mod(ExampleWar FOLDER "CnP Example - War")
cnp_mod_plugin(ExampleWar plugin CnPExampleWar.esp)
# Its scripts call CnP's Papyrus API, and SKSE's.
cnp_mod_scripts(ExampleWar Source/Scripts IMPORTS "${CNP_SKSE_SCRIPT_SOURCES}" "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/papyrus")
install(DIRECTORY Source DESTINATION . COMPONENT ExampleWar)
