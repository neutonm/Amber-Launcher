-- Run from the launcher root with Lua and LuaFileSystem.
lfs                     = require("lfs")
LAUNCHER_NAME, _OS_NAME = "AmberLauncher", "Linux"
events, AL              = {}, {}
function AL_print() end
dofile("Scripts/Launcher/_const.lua")
FS = require("Scripts.Launcher._filesystem")
for _, file in ipairs({"OptionsAPI", "LauncherLocalisation", "ModalMods", "ModalUpdater"}) do
    dofile("Scripts/Launcher/"..file..".lua")
end

local root = os.tmpname()
assert(os.remove(root))
assert(lfs.mkdir(root))
local function write(path, text)
    assert(FS.DirectoryEnsure(FS.PathGetDirectory(path)))
    local f = assert(io.open(path, "wb"))
    assert(f:write(text))
    assert(f:close())
end
local function read(path)
    local f = assert(io.open(path, "rb"))
    local data = f:read("*a")
    f:close()
    return data
end

GAME_CURRENT, GAME_DESTINATION_PATH = {key = "AMBER"}, root.."/game"
AppPath         = GAME_DESTINATION_PATH.."/"
MOD_ACTIVE_PATH = AppPath.."Data/Launcher/Mods/_active.lua"
local api       = AppPath.."Scripts/Modules/ModAPI.lua"
local settings  = AppPath.."Scripts/ModSettings/"
local text      = settings.."sample_text.lua"
local originals = {"Common.lua", "Quests.lua", "Scripts.lua"}
for _, name in ipairs(originals) do write(AppPath.."Scripts/Localization/"..name, name) end

local languages = {launcher = "en_US", core = "de_de", mod = "uk_ua"}
function AL_ContentLanguages() return languages, 1 end
local refreshUI = AL_RefreshUI
function AL_RefreshUI() end
local applies = 0
local sample  = {id = "sample", root = root.."/sample", download = false, localisation = true,
    onApply = function() applies = applies + 1 end,
    options = {{id = "enabled", title = "Enabled", type = UIWIDGET.CHECKBOX, default = true},
             {id = "key", title = "Key", type = UIWIDGET.KEY, default = 65, section = "Keys"}}}
local other = {id = "other", root = root.."/other", download = false, localisation = true}
local plain = {id = "plain", root = root.."/plain", download = false}
function AL_ScanMods() return {sample, other, plain} end
write(sample.root.."/Locales/en_US.lua", 'return {name = "Example", game = {Hint = "Hint"}}')
write(sample.root.."/Locales/de_DE.lua", 'return {name = "Beispiel", game = {Hint = "Hinweis"}}')
write(sample.root.."/Locales/uk_UA.lua", 'return {game = {Hint = "Підказка"}}')
write(sample.root.."/Locales/fr_FR.lua", 'return {name = "Exemple"}')
write(other.root.."/Locales/en_US.lua", 'return {game = {Hint = "Other"}}')
write(plain.root.."/Locales/de_DE.lua", 'return {name = "Nur Menü"}')

-- Simulate the native form response. Only real game translations are selectable.
local function choose(before, after, active)
    function AL.UICall(event, mods)
        assert(event == UIEVENT.MODAL_MODS, tostring(mods))
        local pages    = mods[1].settings
        local language = pages[1][1]
        for _, mod in ipairs(mods) do
            assert(mod.settings[1][2].type == UIWIDGET.LINE)
        end
        assert(#pages == 3 and not pages[1].tab and pages[2][1].id == "enabled")
        assert(language.type == UIWIDGET.POPUP and not language.disabled and language.reset == 0)
        assert(table.concat(language.optTitle, ",") == "Auto,Deutsch,English,Українська")
        assert(language.default == before and mods[1].name == "Example")
        local disabled = mods[3].settings[1][1]
        assert(disabled.disabled and disabled.default == 0 and #disabled.optTitle == 1)
        return {status = true, order = {"sample","other","plain"},
            active  = {sample = active, other = true, plain = true},
            options = {sample = {[language.id] = after, enabled = 1, key = 65}}}
    end
    assert(ModalShowModManager())
end

choose(0, 0, true)
local data = dofile(text)
assert(data.locale == "uk_UA" and data.codepage == 1251 and data.game.Hint == "Підказка" and not data.name)
assert(not FS.IsFilePresent(settings.."plain_text.lua"))
assert(read(api) == read("Data/Launcher/Modules/ModAPI.lua"))
-- Exercise the pre-bindings upgrade and a failed copy without replacing
-- unknown modules that may have shipped with a newer game.
local legacy = "return {}"
function AL.SHA256HashFile(path)
    if read(path) == legacy then return "30cce6b6154959cf229f78804b7039ae0012bc8f0a44f9e1f8d8ec8c4e875e13" end
    return "unknown"
end
write(api, legacy)
local copy    = FS.FileCopyTo
FS.FileCopyTo = function() return false end
assert(not AL_SyncModLanguages() and read(api) == legacy)
FS.FileCopyTo = copy
assert(AL_SyncModLanguages() and read(api) == read("Data/Launcher/Modules/ModAPI.lua"))
assert(not FS.IsFilePresent(api..".previous"))
write(api, read(api).."\n-- newer game build")
languages.mod = "fr_fr"
assert(AL_SyncModLanguages() and dofile(text).locale == "de_DE")
languages.core = "pl_pl"
assert(AL_SyncModLanguages() and dofile(text).locale == "en_US")
local previous = applies
choose(0, 1, true)
assert(dofile(text).game.Hint == "Hinweis" and applies == previous)
languages = {core = "uk_ua"}
assert(AL_SyncModLanguages() and dofile(text).locale == "de_DE")
assert(AL_ReinstallMod("sample") and dofile(text).locale == "de_DE")
assert(os.remove(text))
assert(AL_SyncModLanguages() and dofile(text).locale == "de_DE")

-- Mock the Windows boundary while exercising the installed module and fallbacks.
local Mod     = dofile(api)
local options = Mod.Settings("sample")
assert(options.enabled and options.key == 65 and not options.__modLanguage)
assert(not next(Mod.Settings("missing")))
string.convert = function(value) return value end
mem = {malloc = function() return {} end, free = function() end, string = function(buf) return buf.value end,
    dll = {kernel32 = {WideCharToMultiByte = function(cp, _, value, _, buf)
        assert(cp == 1252)
        buf.value = value
        return #value
    end}}}
local defaults   = {Hint = "English", Missing = "Fallback"}
local translated = Mod.Localize("sample", defaults)
assert(translated.Hint == "Hinweis" and translated.Missing == "Fallback" and defaults.Hint == "English")
assert(Mod.Localize("other", defaults).Hint == "Other")
write(text, "broken")
assert(Mod.Localize("sample", defaults).Hint == "English")
choose(1, 0, true)
assert(dofile(text).locale == "uk_UA")
choose(0, 1, false)
assert(not FS.IsFilePresent(text) and Mod.Localize("sample", defaults).Hint == "English")
assert(AL_InstallMod("sample") and dofile(text).locale == "de_DE")

-- Refresh a catalogue changed by the updater without a game language change.
events.BeforeUpdate(false)
write(sample.root.."/Locales/de_DE.lua", 'return {game = {Hint = "Neu"}}')
function AL_RefreshAppliedLocalisation() return true, false end
AL_RefreshUI = refreshUI
function AL_AvailableBackup() return false end
function AL_GetSelectableGames() return {} end
function AL.UICall(event)
    assert(event == UIEVENT.LANGUAGE)
    return {status = true}
end
events.AfterUpdate(false)
assert(dofile(text).game.Hint == "Neu")
assert(AL_UninstallMod("sample") and not FS.IsFilePresent(text))
assert(dofile(settings.."other_text.lua").game.Hint == "Other")
assert(read(api):match("newer game build$"))
for _, name in ipairs(originals) do assert(read(AppPath.."Scripts/Localization/"..name) == name) end
assert(FS.PathDelete(root))
print("Mod localisation tests passed")
