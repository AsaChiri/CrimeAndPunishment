# CnP Example - Ambush: an encounter of its own, with its enforcer alias and responses, ending in custody or cancelled (docs/design/05 §6), a plugin,
# its scripts, its definitions and a law file that pairs it with CnP Example - Hunters.
cnp_mod(ExampleAmbush FOLDER "CnP Example - Ambush")
cnp_mod_plugin(ExampleAmbush plugin CnPExampleAmbush.esp)
# Its scripts call CnP's Papyrus API, and SKSE's.
cnp_mod_scripts(ExampleAmbush Source/Scripts IMPORTS "${CNP_SKSE_SCRIPT_SOURCES}" "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/papyrus")
install(DIRECTORY SKSE Interface Source DESTINATION . COMPONENT ExampleAmbush)
