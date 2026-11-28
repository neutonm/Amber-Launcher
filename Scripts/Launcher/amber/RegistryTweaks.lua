-- COMMAND:     RegistryTweaks
-- DESCRIPTION: Tweaks MM vars in Windows Registry for best gameplay experience

local _GameRegistryValues = {

    { key = "2dacceloff",         value = 0 },
    { key = "3DSoundAvailable",   value = 1 },
    { key = "D3DAvailable",       value = 1 },
    { key = "Colored Lights",     value = 0 },
    { key = "Use D3D",            value = 1 },
    { key = "Disable3DSound",     value = 0 },
    { key = "startinwindow",      value = 0 },
}

local function _RegistryTweaks()

    AL_print("[Game] Tweaking windows registry...")

    for i = 1, #_GameRegistryValues do
        local entry = _GameRegistryValues[i]
        AL.SetRegistryKey(entry.key, entry.value)
        AL_ConfigProgress(i / #_GameRegistryValues)
    end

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
