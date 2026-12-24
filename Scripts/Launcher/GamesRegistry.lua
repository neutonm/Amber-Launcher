-- FILE:        GamesRegistry.lua

local _Activated = false

GAME_REGISTRY_DEFAULTS = {
    MM7 = {
        ["2dacceloff"]          = 0,
        ["3DSoundAvailable"]    = 1,
        ["D3DAvailable"]        = 1,
        ["Colored Lights"]      = 0,
        ["Use D3D"]             = 1,
        ["Disable3DSound"]      = 0,
        ["startinwindow"]       = 0,
        ["Tinting"]             = 0
    }
}

function AL_SetGameRegistryValues(values, context)

    local ownContext = context == nil
    context = context or AL_ConfigContext()
    local saved = true
    for name, value in pairs(values) do
        AL.SetRegistryKey(name, value)
        saved = context:Set("project", "Registry", name, value) and saved
    end
    if ownContext then saved = context:Close(saved) and saved end
    return saved
end

function events.GameActivated()

    if not _Activated then
        _Activated = true
        return
    end
    local defaults = GAME_REGISTRY_DEFAULTS[GAME_CURRENT.baseGame]
    if not defaults then return end
    local context = AL_ConfigContext()
    local values  = {}
    for name, value in pairs(defaults) do
        values[name] = assert(tonumber(context:Get("project", "Registry", name, value)), "Invalid registry setting")
    end
    local applied = AL_SetGameRegistryValues(values, context)
    assert(context:Close(applied) and applied, "Cannot save game registry settings")
end
