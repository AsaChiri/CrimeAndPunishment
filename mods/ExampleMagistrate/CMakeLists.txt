# CnP Example - Magistrate: custody as an escort to court, with an escape, and sentencing as a courtroom scene (docs/design/05 §6), a plugin, its
# scripts, its definitions and a law file that makes it Whiterun's presenter.
cnp_mod(ExampleMagistrate FOLDER "CnP Example - Magistrate")
cnp_mod_plugin(ExampleMagistrate plugin CnPExampleMagistrate.esp)
# Its scripts call CnP's Papyrus API, and SKSE's.
cnp_mod_scripts(ExampleMagistrate Source/Scripts IMPORTS "${CNP_SKSE_SCRIPT_SOURCES}" "${PROJECT_SOURCE_DIR}/CrimeAndPunishment/papyrus")
install(DIRECTORY SKSE Interface Source DESTINATION . COMPONENT ExampleMagistrate)
