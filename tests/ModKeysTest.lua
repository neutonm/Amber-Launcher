-- Run with Lua or LuaJIT. Optionally preload MMExtension's Core/EventsList.lua.
if not events then
    local handlers = {}
    events = {}
    function events.Add(name, handler)
        handlers[name] = handlers[name] or {}
        table.insert(handlers[name], handler)
    end
    function events.call(name, t)
        for _, handler in ipairs(handlers[name] or {}) do handler(t) end
    end
end

const = {Keys = {R = 82, F5 = 116, CTRL = 17, CONTROL = 17, LBUTTON = 1, RBUTTON = 2, MBUTTON = 4}}
local Mod      = dofile("Data/Launcher/Modules/ModAPI.lua")
local settings = {sort = 116, off = 0, left = 1, right = 2, middle = 4}
local actions  = {
    {id = "off",    default = 82,  hint = "Disabled"},
    {id = "first",  default = 116, hint = "Unavailable"},
    {id = "sort",   default = 82,  hint = "Sort"},
    {id = "left",   default = 0},
    {id = "right",  default = 0},
    {id = "middle", default = 0},
    {id = "alias",  default = 17,  hint = "Alias"},
    {id = "other",  default = 255, hint = "Unknown"},
}
local calls = {}
local bound = Mod.BindKeys(settings, actions, function(action, t)
    assert(not t.Handled)
    calls[#calls + 1] = action.id
    return action.id ~= "first"
end)
assert(bound[1].key == 0 and bound[1].hint == "Disabled")
assert(bound[3].key == 116 and bound[3].hint == "Sort (F5)")
assert(bound[7].hint == "Alias (CTRL)" and bound[8].hint == "Unknown (255)")
assert(actions[3].hint == "Sort" and not actions[3].key)

-- A second mod must never see an already consumed shortcut.
Mod.BindKeys({}, {{id = "conflict", default = 116}}, function() error("duplicate") end)
events.call("KeyDown", {Key = 0})
events.call("KeyDown", {Key = 82})
events.call("KeyDown", {Key = 116, Handled = true})
events.call("KeyDown", {Key = 116, WasPressed = true})
events.call("WindowMessage", {Msg = 0x201, Handled = true})
events.call("WindowMessage", {Msg = 0x202})
assert(#calls == 0)
local press = {Key = 116}
events.call("KeyDown", press)
assert(press.Handled and table.concat(calls, ",") == "first,sort")
for _, msg in ipairs({0x201, 0x204, 0x207}) do
    local click = {Msg = msg}
    events.call("WindowMessage", click)
    assert(click.Handled)
end
assert(table.concat(calls, ",") == "first,sort,left,right,middle")

for _, invalid in ipairs({-1, 256, 1.5, false, "116"}) do
    local keys = Mod.BindKeys({test = invalid}, {{id = "test", default = 82}}, function() return false end)
    assert(keys[1].key == 82)
end
local ignored = {Key = 82}
events.call("KeyDown", ignored)
assert(not ignored.Handled)
print("Mod key binding tests passed")
