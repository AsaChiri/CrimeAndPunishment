# CnP, the mod (02 §2): its DLL, a folder of src per layer (02 §3), its Papyrus API and its ESM.

# The core has no game dependency.
add_subdirectory(src/core)
# CnP's menu over the public API, and its pages drawn with SKSE Menu Framework's ImGui; game-free as well.
add_subdirectory(src/ui)
add_subdirectory(src/pages)
add_subdirectory(src/bridge)
add_subdirectory(src/plugin)

cnp_mod(CrimeAndPunishment FOLDER CrimeAndPunishment DLL CrimeAndPunishment)
cnp_mod_scripts(CrimeAndPunishment papyrus)
cnp_mod_plugin(CrimeAndPunishment plugin CrimeAndPunishment.esm)
install(FILES papyrus/CnP.psc DESTINATION Source/Scripts COMPONENT CrimeAndPunishment)
install(DIRECTORY SKSE DESTINATION . COMPONENT CrimeAndPunishment)
