-- COMMAND:     RegistryTweaks
-- DESCRIPTION: Tweaks MM vars in Windows Registry for best gameplay experience

local function _RegistryTweaks()

    AL_print("[Game] Tweaking windows registry...")

    if not AL_SetGameRegistryValues(GAME_REGISTRY_DEFAULTS[GAME_CURRENT.baseGame]) then return false end
    AL_ConfigProgress(1)

    AL_print("[Game] Done!")
    return true
end

function events.GameActivated(gameID)

    if gameID ~= MODID.AMBER and gameID ~= MODID.AMBERBETA then return end
    AL.CommandAdd("RegistryTweaks", _RegistryTweaks, -60)
end

function events.GameDeactivated(gameID)

    if gameID ~= MODID.AMBER and gameID ~= MODID.AMBERBETA then return end
    AL.CommandRemove("RegistryTweaks")
end
