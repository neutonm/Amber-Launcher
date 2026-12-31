-- Optional MMExtension mods use the same UTF-8 catalogues as the launcher.
local Localisation = {}

-- A mod can offer languages even when there is no full game translation.
local codepages = {
    cs_CZ = 1250, hu_HU = 1250, pl_PL = 1250,
    ru_RU = 1251, uk_UA = 1251,
    de_DE = 1252, en_US = 1252, es_ES = 1252, fr_FR = 1252, it_IT = 1252,
}

local function locale(code)
    if not code then return end
    if code == "en_en" then return "en_US" end
    return code:sub(1, 3)..code:sub(4):upper()
end

local function strings(mod, code)
    if not codepages[code] then return end
    local game = AL_LoadCatalogue(mod.root, code).game
    if type(game) ~= "table" then return end
    local text = {}
    for key, value in pairs(game) do
        if type(key) == "string" and type(value) == "string" then text[key] = value end
    end
    if next(text) then return text end
end

function Localisation.Catalogue(mod, languages)
    local candidates = {
        languages.selection or false,
        locale(languages.mod) or false,
        locale(languages.core) or false,
        "en_US",
    }
    for _, code in ipairs(candidates) do
        local game = strings(mod, code)
        if game then return {locale = code, codepage = codepages[code], game = game} end
    end
    return {locale = "en_US", codepage = codepages.en_US, game = {}}
end

-- Keep this launcher preference out of the mod's option IDs, hooks and settings.
function Localisation.AddSelector(mod, pages, saved)
    local labels, codes = {AL_Text("launcher", "choice.Auto")}, {"auto"}
    local id, selected  = "__modLanguage", 0
    local ids           = {}
    for _, option in ipairs(mod.options or {}) do ids[option.id] = true end
    while ids[id] do id = id.."_" end
    if mod.localisation then
        for _, language in ipairs(AL_GetUILanguages()) do
            if strings(mod, language.code) then
                if language.code == saved then selected = #codes end
                labels[#labels + 1] = language.name
                codes[#codes + 1]   = language.code
            end
        end
    end
    local widget = {
        id       = id, type = UIWIDGET.POPUP, title = AL_Text("launcher", "languagemod.title"),
        tooltip  = AL_Text("launcher", "mods.language.tooltip"),
        optTitle = labels, default = selected, reset = 0, disabled = #codes == 1,
    }
    local common
    for index, page in ipairs(pages) do
        if not page.tab then
            common = table.remove(pages, index)
            break
        end
    end
    if not common and #pages == 1 then common = table.remove(pages) end
    common = common or {tab = false, sectionName = ""}
    table.insert(pages, 1, common)
    table.insert(common, 1, widget)
    table.insert(common, 2, {id = id.."Divider", type = UIWIDGET.LINE, title = "", default = 0})
    return function(values)
        if widget.disabled then return end
        local value = values[id]
        assert(AL_ValidateOptionValue(widget, value, labels), "Invalid mod language")
        return codes[value + 1]
    end
end

return Localisation
