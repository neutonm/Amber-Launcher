-- FILE:        ModalUpdater.lua
-- DESCRIPTION: Launcher / Mod Updater script

local _oldMods = {}
local _locale, _archiveHash, _localeFailed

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

function ModalShowUpdater(startUpdate)

    local uiResponse = AL.UICall(UIEVENT.MODAL_UPDATER, startUpdate == true)
    if uiResponse and uiResponse.status == true then

        local message = AL_Text("launcher", "updater.success")
        if _localeFailed then
            message = message.."\n\n"..AL_Text("launcher", "updater.localeFailed")
        end
        if uiResponse.modSkipped then
            message = message.."\n\n"..AL_Text("launcher", "updater.modSkipped")
        end
        if uiResponse.launcherUpdated then
            message = message.."\n\n"..AL_Text("launcher", "updater.restart")
        end

        AL.UICall(
            UIEVENT.MODAL_MESSAGE,
            message
        )

        if not uiResponse.launcherUpdated then
            AL_DetectMod(GAME_DESTINATION_PATH, true)
            AL.UICall(UIEVENT.MAIN)
            return
        end

        if OS_NAME == "Windows" then
            os.execute(LAUNCHER_NAME..".exe")
        else
            os.execute("./"..LAUNCHER_NAME)
        end

        AL.UICall(UIEVENT.EXITAPP)
    end
end

function events.BeforeUpdate(gameUpdate)

    _oldMods = AL_ScanMods()
    _locale, _archiveHash, _localeFailed = nil, nil, false
    local context = AL_ConfigContext()
    local applied = context:Get("project", "Localisation", "AppliedMod")
    context:Close(false)
    for _, locale in ipairs(context.locales) do
        if locale.modArchive and (applied == locale.code or applied == locale.name) then
            _locale = locale
            if not gameUpdate then _archiveHash = AL.SHA256HashFile(locale.modArchive) end
            break
        end
    end
end

function events.AfterUpdate(gameUpdate)

    local reapplied = false
    if _locale and (gameUpdate or _archiveHash ~= AL.SHA256HashFile(_locale.modArchive)) then
        _locale.modAvailable = lfs.attributes(_locale.modArchive, "mode") == "file"
        local context = AL_ConfigContext()
        local ok, applied = pcall(AL_SetLocalisation, context, "mod", _locale.code)
        reapplied = context:Close(true) and ok and applied
        _localeFailed = not reapplied
    end
    AL_RefreshUI(true)
    AL_print("[Updater] Checking mods...")
    _UpdateMods()
    if reapplied and not AL_SyncModLanguages() then _localeFailed = true end
    AL_print("[Updater] Done!")
end
