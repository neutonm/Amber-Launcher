-- FILE:        OptionsAPI.lua

function AL_ValidateOptionValue(option, value, choices)

    if option.type == UIWIDGET.LINE then return value == nil or value == 0 end
    if option.type == UIWIDGET.EDIT then return type(value) == "string" end
    if type(value) ~= "number" or value % 1 ~= 0 then return false end
    if option.type == UIWIDGET.KEY then return value >= 0 and value <= 255 end
    local count = choices and #choices or 2
    local limit = option.type == UIWIDGET.LISTBOX and 2^count - 1 or count - 1
    if option.type == UIWIDGET.CHECKBOX then limit = 1 end
    return value >= 0 and value <= limit
end

function AL_BuildOptions(options, context, read, scope)

    scope = scope or "game"

    local sections, bySection, displayed, ids = {}, {}, {}, {}
    for _, option in ipairs(options) do
        assert(type(option.id) == "string" and option.id ~= "" and not ids[option.id], "Invalid option ID")
        assert(option.type == UIWIDGET.LINE or type(option.title) == "string", "Option title is required")
        assert(option.tooltip == nil or type(option.tooltip) == "string", "Invalid option tooltip")
        assert(type(option.type) == "number" and option.type % 1 == 0 and
            option.type > UIWIDGET.NULL and option.type < UIWIDGET.MAX, "Invalid option widget type")
        assert(option.tab == nil or type(option.tab) == "boolean" or
            type(option.tab) == "string" and option.tab ~= "", "Invalid option tab")
        ids[option.id] = true
        local key = option.section or "General"
        assert(type(key) == "string" and key ~= "", "Invalid option section")
        local section = bySection[key]
        if not section then
            section = {key = key}
            bySection[key] = section
        end
        if option.tab ~= nil then
            assert(section.tab == nil or section.tab == option.tab, "Conflicting tab for section "..key)
            section.tab = option.tab
        end
        local choices = option.optTitle
        if type(choices) == "function" then choices = choices(context) end
        assert(choices == nil or type(choices) == "table", "Invalid option choices")
        if option.type == UIWIDGET.RADIO or option.type == UIWIDGET.POPUP or option.type == UIWIDGET.LISTBOX then
            assert(choices ~= nil, "Missing choices for "..option.id)
        end
        if choices == nil or #choices > 0 then
            assert(#displayed < 96, "Too many options")
            assert(choices == nil or #choices <= 32, "Too many option choices")
            if choices then
                for _, title in ipairs(choices) do
                    assert(type(title) == "string", "Option labels must be strings")
                end
            end
            local value = option.default
            if option.type == UIWIDGET.LINE then value = 0
            elseif read then value = read(option, context[option.id])
            elseif option.read then value = option.read(context) end
            assert(AL_ValidateOptionValue(option, value, choices), "Invalid default for "..option.id)
            local labels = choices and {}
            for i, title in ipairs(choices or {}) do
                local key = type(option.optTitle) == "function" and "choice."..title or option.id..".choice."..i
                labels[i] = AL_Text(scope, key, title)
            end
            local widget = {id = option.id, title = option.type == UIWIDGET.LINE and "" or AL_Text(scope, option.id..".title", option.title),
                            tooltip = AL_Text(scope, option.id..".tooltip", option.tooltip or ""),
                            type = option.type, optTitle = labels, default = value}
            local reset = option.default
            if type(reset) == "function" then reset = reset(context) end
            if reset ~= nil and option.type ~= UIWIDGET.LINE then
                if read then reset = read(option, reset) end
                assert(AL_ValidateOptionValue(option, reset, choices), "Invalid reset value for "..option.id)
                widget.reset = reset
            end
            section[#section + 1] = widget
            if #section == 1 then sections[#sections + 1] = section end
            displayed[#displayed + 1] = {definition = option, widget = widget, choices = choices}
        end
    end
    local pages, byPage = {}, {}
    for _, section in ipairs(sections) do
        local key = section.tab
        if key == nil or key == true then key = section.key end
        local page = byPage[key]
        if not page then
            page = {tab = key ~= false, sectionName = key == false and "" or
                AL_Text(scope, "section."..key, AL_Text("launcher", "section."..key, key))}
            if scope == "game" and key == "Launcher" and GAME_CURRENT then
                page.gameFolder = GAME_CURRENT.destinationPath
                page.browseTitle = AL_Text("launcher", "browsegamefolder.title", "Browse Game Folder")
            end
            byPage[key] = page
            pages[#pages + 1] = page
        end
        for _, widget in ipairs(section) do page[#page + 1] = widget end
    end
    return pages, displayed
end

function AL_ReadOptionValues(displayed, values)

    assert(type(values) == "table", "Missing option values")
    local result = {}
    for _, shown in ipairs(displayed) do
        local widget = shown.widget
        local value  = values[widget.id]
        assert(AL_ValidateOptionValue(widget, value, widget.optTitle), "Invalid value for "..widget.id)
        result[widget.id] = value
    end
    return result
end
