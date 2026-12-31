-- FILE:        ModalUpdater.lua
-- DESCRIPTION: Launcher / Mod Updater script

local _oldMods = {}
local _newMods = {}
local _localeFailed

local function _isVersionNewer(vNew, vOld)
    local a1,a2,a3 = AL_ParseVersion(vNew)
    local b1,b2,b3 = AL_ParseVersion(vOld)
    if a1 ~= b1 then return a1 >  b1 end
    if a2 ~= b2 then return a2 >  b2 end
    return a3 >  b3
end

local function _UpdateMods()

    -- Reinstall updated Mods
    local newMods = AL_ScanMods()
    local oldById = {}

    for _, m in ipairs(_oldMods) do
        oldById[m.id] = m
    end

    for _, m in ipairs(newMods) do
        local prev = oldById[m.id]
        if not prev then
            _newMods[#_newMods + 1] = AL_Text(m.root, "name", m.name or m.id)
        end
        if prev and prev.version and m.version and
            _isVersionNewer(m.version, prev.version) and AL_IsModActive(m.id) then
            AL_print(string.format(
                "[Updater] %s upgraded %s → %s - reinstalling...",
                m.id, tostring(prev.version), tostring(m.version)
            ))
            local ok, err = AL_ReinstallMod(m.id)
            if not ok then AL_print("[Updater] Failed to reinstall "..m.id..": "..tostring(err)) end
        end
    end
end

function AL_ShowUpdateSuccess(modSkipped, launcherUpdated, autoConfig)
    local message = AL_Text("launcher", "updater.success")
    if _localeFailed then
        message = message.."\n\n"..AL_Text("launcher", "updater.localeFailed")
    end
    if modSkipped then
        message = message.."\n\n"..AL_Text("launcher", "updater.modSkipped")
    end
    if #_newMods > 0 then
        message = message.."\n\n"..AL_Text("launcher", "updater.newMods"):format(table.concat(_newMods, ", "))
    end
    if launcherUpdated then
        local key = autoConfig and "updater.restart" or "updater.restartOnClose"
        message = message.."\n\n"..AL_Text("launcher", key)
    end
    AL.UICall(UIEVENT.MODAL_MESSAGE, message)
    if not launcherUpdated then AL_DetectMod(GAME_DESTINATION_PATH, true) end
end

function ModalShowUpdater(startUpdate)

    local uiResponse = AL.UICall(UIEVENT.MODAL_UPDATER, startUpdate == true)
    if uiResponse and uiResponse.status == true then
        if startUpdate then
            AL_ShowUpdateSuccess(uiResponse.modSkipped, uiResponse.launcherUpdated, true)
        end
        if not uiResponse.launcherUpdated then
            AL.UICall(UIEVENT.MAIN)
            return
        end

        AL.UICall(UIEVENT.EXITAPP)
    end
end

function events.BeforeUpdate(gameUpdate)

    _oldMods = AL_ScanMods()
    _newMods = {}
    _localeFailed = false
end

function events.AfterUpdate(gameUpdate)

    local success = AL_RefreshAppliedLocalisation(gameUpdate)
    _localeFailed = not success
    AL_RefreshUI(true)
    AL_print("[Updater] Checking mods...")
    _UpdateMods()
    -- Optional mod catalogues can change even when the game language archives did not.
    if success and not AL_SyncModLanguages() then _localeFailed = true end
    AL_print("[Updater] Done!")
end
