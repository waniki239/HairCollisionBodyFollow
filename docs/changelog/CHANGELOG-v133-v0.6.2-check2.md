# v133 (v0.6.2-check2)
- The FSMP message listener is registered at SKSE's kPostLoad instead of while HCBF loads, as FSMP's PluginAPI.h asks for.
  SKSE 2.0.x (Skyrim 1.5.97) adds each DLL to its list only after loading it, in name order. HairCollisionBodyFollow.dll comes
  before hdtsmp64.dll, so the registration failed and HCBF did nothing. SKSE 2.2.x knows all plugins beforehand.
- Reported on Nexus with SKSE 2.0.20. Not tested in game.
