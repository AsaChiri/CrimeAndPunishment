# CnP Starter Pack - Vanilla Guard Scenes: the guards' encounters and presenter (docs/design/03 §5.2), a plugin and definitions.
cnp_mod(VanillaGuardScenes FOLDER "CnP Starter Pack - Vanilla Guard Scenes")
cnp_mod_plugin(VanillaGuardScenes plugin VanillaGuardScenes.esp)
install(DIRECTORY SKSE DESTINATION . COMPONENT VanillaGuardScenes)
