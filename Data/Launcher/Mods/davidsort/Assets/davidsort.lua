-- Inventory shortcuts and paperdoll buttons
local Mod         = require("ModAPI")
local settings    = Mod.Settings("davidsort")
local showOverlay = settings.showOverlay ~= false
local txt         = Mod.Localize("davidsort", {
    Previous    = "Previous bag",
    Next        = "Next bag",
    Sort        = "Sort this inventory",
    SortAll     = "Sort all inventories",
    Alchemy     = "Toggle recipient for alchemy items",
    Identify    = "Toggle recipient for unidentified items",
    Sorted      = "Inventory sorted",
    SortedAll   = "All inventories have been sorted",
    AlchemyOn   = "%s will receive alchemy items when sorting",
    AlchemyOff  = "No alchemy preference when sorting",
    IdentifyOn  = "%s will receive unidentified items when sorting",
    IdentifyOff = "No preference for unidentified items when sorting",
    Bag         = "Bag: %s",
})

local function inInventory()
    return Game.CurrentScreen == const.Screens.Inventory
        and Game.CurrentCharScreen == const.CharScreens.Inventory
        and not Game.DialogLogic.PlayerRingsOpen
end

local function available(action)
    return not action.bag or (type(MultiBag) == "table" and type(MultiBag[action.bag]) == "function")
end

local sortInventory

local function activate(action)
    local p = Game.CurrentPlayer
    if not inInventory() or p < 0 or p > Party.High or not available(action) then
        return false
    end
    if action.preference then
        local enabled = vars[action.preference] ~= p
        vars[action.preference] = enabled and p or -1
        Game.ShowStatusText(enabled and action.on:format(Party[p].Name) or action.off)
    elseif Mouse.Item.Number ~= 0 then
        -- The sorter uses Mouse.Item to put each item back.
        return false
    elseif action.bag then
        MultiBag.CurrentBag = MultiBag.CurrentBag or {}
        MultiBag.CurrentBag[p] = MultiBag.CurrentBag[p] or 1
        MultiBag[action.bag](p)
        Game.ShowStatusText(txt.Bag:format(tostring(MultiBag.CurrentBag[p])))
    else
        sortInventory(action.all)
        Game.ShowStatusText(action.all and txt.SortedAll or txt.Sorted)
    end
    return true
end

-- Columns in btn_davidsort are left, right, person, party, potion, question.
local actions = Mod.BindKeys(settings, {
    {id = "prevBag",  default = const.Keys.B, column = 0, hint = txt.Previous, bag = "PrevBag"},
    {id = "sort",     default = const.Keys.R, column = 2, hint = txt.Sort,     all = false},
    {id = "sortAll",  default = const.Keys.T, column = 3, hint = txt.SortAll,  all = true},
    {id = "alchemy",  default = const.Keys.Y, column = 4, hint = txt.Alchemy,
        preference = "alchemyPlayer", on = txt.AlchemyOn, off = txt.AlchemyOff},
    {id = "identify", default = const.Keys.U, column = 5, hint = txt.Identify,
        preference = "identifyPlayer", on = txt.IdentifyOn, off = txt.IdentifyOff},
    {id = "nextBag",  default = const.Keys.N, column = 1, hint = txt.Next,     bag = "NextBag"},
}, activate)

local atlas                  = "btn_davidsort"
local left, right, top, size = 479, 632, 8, 24

local function addButton(dlg, action, x)
    local function sprite(row)
        return {atlas, Margin = {Left = -action.column * size, Top = -row * size}}
    end
    return dlg:Add{
        Left = x, Top = top, Width = size, Height = size,
        ClipMargin = {Left = x, Top = top, Right = dlg.Dlg.Width - x - size,
            Bottom = dlg.Dlg.Height - top - size},
        InPlace = true, DrawStyle = true,
        Icons = {Normal = sprite(2), Down = sprite(3), Active = sprite(0),
            Disabled = sprite(3), ActiveDown = sprite(1)},
        Hint = action.hint, Sound = 66,
        OnTriggerClick = function(_, click)
            if not available(action) or (not action.preference and Mouse.Item.Number ~= 0) then
                click.Cancel = true
            end
        end,
        OnClick = function() activate(action) end,
    }
end

function events.BeforeDrawDialog(t)
    if not showOverlay or t.DlgID ~= const.DlgID.Inventory then
        return
    end
    local visible = inInventory()
    local dlg = t.Dialog.CustomDialog
    if visible and not (dlg and dlg.SortButtons) then
        dlg = CustomDialog(t.Dialog)
        dlg.SortButtons = {}
        local bmp = dlg.IconCache[atlas]
        if bmp.Image ~= 0 and bmp.Width == 6 * size and bmp.Height == 4 * size then
            local step = (right - left - size) / (#actions - 1)
            for i, action in ipairs(actions) do
                dlg.SortButtons[i] = addButton(dlg, action, left + math.floor((i - 1) * step + 0.5))
            end
        end
    end
    if not (dlg and dlg.SortButtons) then
        return
    end
    for i, button in ipairs(dlg.SortButtons) do
        local action = actions[i]
        -- MMExtension's Disabled flag removes the hit area, which would pass
        -- clicks through to equipment. Keep it and cancel unavailable actions.
        local unavailable = not available(action)
        local hint = unavailable and "" or action.hint
        if button.Visible ~= visible or button.Hint ~= hint then
            button.Visible, button.Hint = visible, hint
            button:UpdateButton()
        end
        local active = action.preference and vars[action.preference] == Game.CurrentPlayer
        button.State = unavailable and "Disabled" or active and "Active" or nil
        button.StateDown = unavailable and "Disabled" or active and "ActiveDown" or nil
    end
end

-- Sorting adapted from MAW
local alchemyItemsOrder, itemSizeMap
function sortInventory(all)

    local lastPlayer = Game.CurrentPlayer
    local itemList   = {}
    local j          = 0

    local low, high
    if all then
        low = 0
        high = Party.High
    else
        low = Game.CurrentPlayer
        high = Game.CurrentPlayer
    end

    -- 1) Collect all items into itemList and clear inventories
    for p = low, high do
        local pl = Party[p]

        local removeList = {}
        for slot = 0, 125 do
            if pl.Inventory[slot] > 0 then
                if pl.Items[pl.Inventory[slot]].BodyLocation == 0 then
                    removeList[-slot - 1] = true
                end

                local it = pl.Items[pl.Inventory[slot]]
                if it.Number > 0 then
                    j = j + 1
                    itemList[j] = {}
                    itemList[j]["Bonus"]           = it.Bonus
                    itemList[j]["Bonus2"]          = it.Bonus2
                    itemList[j]["BonusExpireTime"] = it.BonusExpireTime
                    itemList[j]["BonusStrength"]   = it.BonusStrength
                    itemList[j]["Broken"]          = it.Broken
                    itemList[j]["Charges"]         = it.Charges
                    itemList[j]["Condition"]       = it.Condition
                    itemList[j]["Hardened"]        = it.Hardened
                    itemList[j]["Identified"]      = it.Identified
                    itemList[j]["MaxCharges"]      = it.MaxCharges
                    itemList[j]["Number"]          = it.Number
                    itemList[j]["Owner"]           = it.Owner
                    itemList[j]["Player"]          = p
                    itemList[j]["Refundable"]      = it.Refundable
                    itemList[j]["Stolen"]          = it.Stolen
                    itemList[j]["TemporaryBonus"]  = it.TemporaryBonus

                    local sizeInfo = itemSizeMap[it.Number]
                    if sizeInfo then
                        itemList[j]["size"] = sizeInfo[2]
                        if itemList[j]["size"] == 1 and sizeInfo[1] > 1 then
                            itemList[j]["size"] = 1.5
                        end
                    else
                        print("Unknown item:", it.Number, Game.ItemsTxt[it.Number].Name)
                        itemList[j]["size"] = 1
                    end

                    pl.Inventory[slot] = 0
                    it.Number = 0
                end
            end
        end

        for slot = 0, 125 do
            if removeList[pl.Inventory[slot]] then
                pl.Inventory[slot] = 0
            end
        end
    end

    -- 2) Configure preferences and sort the master item list
    vars.alchemyPlayer  = vars.alchemyPlayer or -1
    vars.identifyPlayer = vars.identifyPlayer or -1

    table.sort(itemList, function(a, b)

        if vars.identifyPlayer >= 0 and (not a["Identified"] or not b["Identified"]) then
            local aa = not a["Identified"] and 1 or 0
            local bb = not b["Identified"] and 1 or 0
            return aa * a["size"] > bb * b["size"]
        end

        if vars.alchemyPlayer >= 0 then
            if Game.Version > 6 then
                if a["Bonus"] == 17 and b["Bonus"] == 17 then
                    return a["size"] > b["size"]
                elseif a["Bonus"] == 17 or b["Bonus"] == 17 then
                    return a["Bonus"] == 17
                end
            end

            local indexA = table.find(alchemyItemsOrder, a["Number"])
            local indexB = table.find(alchemyItemsOrder, b["Number"])
            if indexA and indexB then
                return indexA < indexB
            elseif indexA or indexB then
                return indexA ~= nil
            end
        end

        if a["size"] == b["size"] then
            local skillA = Game.ItemsTxt[a["Number"]].Skill
            local skillB = Game.ItemsTxt[b["Number"]].Skill

            if skillA == skillB then
                return a["Number"] < b["Number"]
            else
                return skillA < skillB
            end
        else
            return a["size"] > b["size"]
        end
    end)

    -- 3) Place items back into inventories with routing rules
    if itemList[1] then

        local alchemy_item_counter = 0
        local alchemy_space_counter = 0
        local partynext = {
            [0] = 1,
            [1] = 2,
            [2] = 3,
            [3] = 2
        }
        local temp_alchemy_player = vars.alchemyPlayer

        for i = 1, #itemList do
            local isAlchemy = table.find(alchemyItemsOrder, itemList[i].Number) ~= nil

            -- Base routing
            if all then
                -- Sort-all: default to original owner
                Game.CurrentPlayer = itemList[i].Player
            else
                -- Single-inventory: default to the one who pressed the key
                Game.CurrentPlayer = lastPlayer
            end

            -- Alchemy override
            if vars.alchemyPlayer >= 0 and isAlchemy then
                alchemy_space_counter = alchemy_space_counter + itemList[i].size
                alchemy_item_counter = alchemy_item_counter + 1

                if alchemy_item_counter > (111 - 1)
                   or alchemy_space_counter > (9 * 14 - 2) then
                    alchemy_item_counter = 0
                    alchemy_space_counter = 0
                    temp_alchemy_player = partynext[temp_alchemy_player]
                end

                Game.CurrentPlayer = temp_alchemy_player
            end

            -- Identify override
            if vars.identifyPlayer >= 0 and not itemList[i].Identified then
                Game.CurrentPlayer = vars.identifyPlayer
            end

            -- Actually place the item
            evt.Add("Items", itemList[i].Number)
            local it = Mouse.Item
            it.Bonus           = itemList[i].Bonus
            it.Bonus2          = itemList[i].Bonus2
            it.BonusExpireTime = itemList[i].BonusExpireTime
            it.BonusStrength   = itemList[i].BonusStrength
            it.Broken          = itemList[i].Broken
            it.Charges         = itemList[i].Charges
            it.Condition       = itemList[i].Condition
            it.Hardened        = itemList[i].Hardened
            it.Identified      = itemList[i].Identified
            it.MaxCharges      = itemList[i].MaxCharges
            it.Owner           = itemList[i].Owner
            it.Refundable      = itemList[i].Refundable
            it.Stolen          = itemList[i].Stolen
            it.TemporaryBonus  = itemList[i].TemporaryBonus
            Mouse:ReleaseItem()
        end
    end

    -- 4) Restore UI focus and cleanup
    Game.CurrentPlayer = lastPlayer
end

-- Empty, cat, rby RBY RBY
alchemyItemsOrder = {
    -- Potions
    220,221,222,223,224,225,226,227,228,229,230,231,232,233,
    234,235,236,237,238,239,240,241,242,243,244,245,246,247,
    248,249,250,251,252,253,254,255,256,257,258,259,260,261,
    262,263,264,265,266,267,268,269,270,271,272,273,

    -- Reagents
    200,205,210,215,
    201,206,211,216,
    202,207,212,217,
    203,208,213,218,
    204,209,214,219
}

itemSizeMap = {
    [1] = {1, 6},
    [2] = {1, 6},
    [3] = {1, 6},
    [4] = {1, 6},
    [5] = {1, 6},
    [6] = {2, 7},
    [7] = {2, 7},
    [8] = {1, 7},
    [9] = {1, 6},
    [10] = {1, 6},
    [11] = {1, 6},
    [12] = {1, 6},
    [13] = {1, 6},
    [14] = {1, 6},
    [15] = {1, 3},
    [16] = {1, 4},
    [17] = {1, 4},
    [18] = {1, 3},
    [19] = {1, 4},
    [20] = {1, 5},
    [21] = {1, 5},
    [22] = {1, 4},
    [23] = {1, 3},
    [24] = {2, 5},
    [25] = {1, 4},
    [26] = {1, 4},
    [27] = {2, 5},
    [28] = {2, 6},
    [29] = {1, 8},
    [30] = {2, 8},
    [31] = {1, 9},
    [32] = {1, 9},
    [33] = {1, 9},
    [34] = {1, 9},
    [35] = {1, 9},
    [36] = {2, 9},
    [37] = {2, 9},
    [38] = {2, 9},
    [39] = {2, 9},
    [40] = {2, 9},
    [41] = {2, 9},
    [42] = {1, 8},
    [43] = {1, 7},
    [44] = {1, 7},
    [45] = {1, 6},
    [46] = {2, 7},
    [47] = {2, 5},
    [48] = {3, 5},
    [49] = {2, 5},
    [50] = {1, 4},
    [51] = {1, 5},
    [52] = {2, 5},
    [53] = {1, 4},
    [54] = {2, 4},
    [55] = {2, 5},
    [56] = {2, 5},
    [57] = {1, 4},
    [58] = {1, 5},
    [59] = {1, 6},
    [60] = {1, 5},
    [61] = {1, 7},
    [62] = {1, 9},
    [63] = {2, 9},
    [64] = {1, 3},
    [65] = {2, 7},
    [66] = {2, 4},
    [67] = {3, 3},
    [68] = {3, 5},
    [69] = {4, 4},
    [70] = {3, 5},
    [71] = {3, 5},
    [72] = {3, 5},
    [73] = {4, 5},
    [74] = {4, 5},
    [75] = {4, 5},
    [76] = {4, 6},
    [77] = {4, 6},
    [78] = {4, 6},
    [79] = {3, 5},
    [80] = {3, 4},
    [81] = {3, 4},
    [82] = {3, 3},
    [83] = {3, 3},
    [84] = {2, 2},
    [85] = {2, 2},
    [86] = {2, 3},
    [87] = {3, 3},
    [88] = {2, 3},
    [89] = {1, 1},
    [90] = {2, 2},
    [91] = {2, 2},
    [92] = {2, 2},
    [93] = {2, 2},
    [94] = {2, 1},
    [95] = {2, 1},
    [96] = {2, 2},
    [97] = {2, 1},
    [98] = {1, 1},
    [99] = {1, 1},
    [100] = {2, 1},
    [101] = {2, 1},
    [102] = {2, 1},
    [103] = {2, 1},
    [104] = {2, 1},
    [105] = {2, 1},
    [106] = {2, 1},
    [107] = {2, 1},
    [108] = {2, 1},
    [109] = {3, 1},
    [110] = {1, 3},
    [111] = {1, 3},
    [112] = {1, 3},
    [113] = {1, 3},
    [114] = {1, 3},
    [115] = {2, 2},
    [116] = {2, 2},
    [117] = {2, 2},
    [118] = {2, 2},
    [119] = {2, 2},
    [120] = {1, 1},
    [121] = {1, 1},
    [122] = {1, 1},
    [123] = {1, 1},
    [124] = {1, 1},
    [125] = {1, 1},
    [126] = {1, 1},
    [127] = {1, 1},
    [128] = {1, 1},
    [129] = {1, 1},
    [130] = {1, 2},
    [131] = {1, 3},
    [132] = {1, 2},
    [133] = {1, 2},
    [134] = {1, 2},
    [135] = {1, 5},
    [136] = {1, 5},
    [137] = {1, 5},
    [138] = {1, 5},
    [139] = {1, 5},
    [140] = {1, 6},
    [141] = {1, 6},
    [142] = {1, 6},
    [143] = {1, 6},
    [144] = {1, 6},
    [145] = {1, 5},
    [146] = {1, 5},
    [147] = {1, 5},
    [148] = {1, 5},
    [149] = {1, 5},
    [150] = {1, 6},
    [151] = {1, 6},
    [152] = {1, 6},
    [153] = {1, 6},
    [154] = {1, 6},
    [155] = {1, 5},
    [156] = {1, 5},
    [157] = {1, 5},
    [158] = {1, 5},
    [159] = {1, 5},
    [160] = {1, 1},
    [161] = {1, 1},
    [162] = {1, 1},
    [163] = {1, 2},
    [164] = {1, 2},
    [165] = {1, 2},
    [166] = {1, 2},
    [167] = {1, 2},
    [168] = {1, 2},
    [169] = {1, 2},
    [170] = {1, 2},
    [171] = {1, 2},
    [172] = {1, 2},
    [173] = {1, 2},
    [174] = {1, 2},
    [175] = {1, 2},
    [176] = {1, 2},
    [177] = {1, 2},
    [178] = {1, 2},
    [179] = {1, 2},
    [180] = {1, 2},
    [181] = {1, 2},
    [182] = {1, 2},
    [183] = {1, 2},
    [184] = {1, 2},
    [185] = {1, 2},
    [186] = {1, 2},
    [187] = {1, 2},
    [188] = {1, 2},
    [189] = {1, 2},
    [190] = {1, 2},
    [191] = {1, 2},
    [192] = {1, 2},
    [193] = {1, 2},
    [194] = {1, 2},
    [195] = {1, 2},
    [196] = {1, 2},
    [197] = {2, 1},
    [198] = {3, 1},
    [199] = {3, 2},
    [200] = {1, 1},
    [201] = {1, 1},
    [202] = {2, 1},
    [203] = {1, 1},
    [204] = {1, 1},
    [205] = {1, 1},
    [206] = {1, 1},
    [207] = {1, 1},
    [208] = {1, 1},
    [209] = {1, 1},
    [210] = {1, 1},
    [211] = {2, 1},
    [212] = {1, 1},
    [213] = {1, 1},
    [214] = {2, 1},
    [215] = {1, 1},
    [216] = {1, 1},
    [217] = {2, 1},
    [218] = {2, 1},
    [219] = {1, 1},
    [220] = {1, 1},
    [221] = {1, 1},
    [222] = {1, 1},
    [223] = {1, 1},
    [224] = {1, 1},
    [225] = {1, 1},
    [226] = {1, 1},
    [227] = {1, 1},
    [228] = {1, 1},
    [229] = {1, 1},
    [230] = {1, 1},
    [231] = {1, 1},
    [232] = {1, 1},
    [233] = {1, 1},
    [234] = {1, 1},
    [235] = {1, 1},
    [236] = {1, 1},
    [237] = {1, 1},
    [238] = {1, 1},
    [239] = {1, 1},
    [240] = {1, 1},
    [241] = {1, 1},
    [242] = {1, 1},
    [243] = {1, 1},
    [244] = {1, 1},
    [245] = {1, 1},
    [246] = {1, 1},
    [247] = {1, 1},
    [248] = {1, 1},
    [249] = {1, 1},
    [250] = {1, 1},
    [251] = {1, 1},
    [252] = {1, 1},
    [253] = {1, 1},
    [254] = {1, 1},
    [255] = {1, 1},
    [256] = {1, 1},
    [257] = {1, 1},
    [258] = {1, 1},
    [259] = {1, 1},
    [260] = {1, 1},
    [261] = {1, 1},
    [262] = {1, 1},
    [263] = {1, 1},
    [264] = {1, 1},
    [265] = {1, 1},
    [266] = {1, 1},
    [267] = {1, 1},
    [268] = {1, 1},
    [269] = {1, 1},
    [270] = {1, 1},
    [271] = {1, 1},
    [272] = {1, 1},
    [273] = {1, 1},
    [274] = {2, 1},
    [275] = {2, 1},
    [276] = {2, 1},
    [277] = {2, 1},
    [278] = {2, 1},
    [279] = {2, 1},
    [280] = {2, 1},
    [281] = {2, 1},
    [282] = {2, 1},
    [283] = {2, 1},
    [284] = {2, 1},
    [285] = {2, 1},
    [286] = {2, 1},
    [287] = {2, 1},
    [288] = {2, 1},
    [289] = {2, 1},
    [290] = {2, 1},
    [291] = {2, 1},
    [292] = {2, 1},
    [293] = {2, 1},
    [294] = {2, 1},
    [295] = {2, 1},
    [296] = {2, 1},
    [297] = {2, 1},
    [299] = {2, 1},
    [300] = {2, 2},
    [301] = {2, 2},
    [302] = {2, 2},
    [303] = {2, 2},
    [304] = {2, 2},
    [305] = {2, 2},
    [306] = {2, 2},
    [307] = {2, 2},
    [308] = {2, 2},
    [309] = {2, 2},
    [310] = {2, 2},
    [311] = {2, 2},
    [312] = {2, 2},
    [313] = {2, 2},
    [314] = {2, 2},
    [315] = {2, 2},
    [316] = {2, 2},
    [317] = {2, 2},
    [318] = {2, 2},
    [319] = {2, 2},
    [320] = {2, 2},
    [321] = {2, 2},
    [322] = {2, 2},
    [323] = {2, 2},
    [324] = {2, 2},
    [325] = {2, 2},
    [326] = {2, 2},
    [327] = {2, 2},
    [328] = {2, 2},
    [329] = {2, 2},
    [330] = {2, 2},
    [331] = {2, 2},
    [332] = {2, 2},
    [333] = {2, 2},
    [334] = {2, 2},
    [335] = {2, 2},
    [336] = {2, 2},
    [337] = {2, 2},
    [338] = {2, 2},
    [339] = {2, 2},
    [340] = {2, 2},
    [341] = {2, 2},
    [342] = {2, 2},
    [343] = {2, 2},
    [344] = {2, 2},
    [345] = {2, 2},
    [346] = {2, 2},
    [347] = {2, 2},
    [348] = {2, 2},
    [349] = {2, 2},
    [350] = {2, 2},
    [351] = {2, 2},
    [352] = {2, 2},
    [353] = {2, 2},
    [354] = {2, 2},
    [355] = {2, 2},
    [356] = {2, 2},
    [357] = {2, 2},
    [358] = {2, 2},
    [359] = {2, 2},
    [360] = {2, 2},
    [361] = {2, 2},
    [362] = {2, 2},
    [363] = {2, 2},
    [364] = {2, 2},
    [365] = {2, 2},
    [366] = {2, 2},
    [367] = {2, 2},
    [368] = {2, 2},
    [369] = {2, 2},
    [370] = {2, 2},
    [371] = {2, 2},
    [372] = {2, 2},
    [373] = {2, 2},
    [374] = {2, 2},
    [375] = {2, 2},
    [376] = {2, 2},
    [377] = {2, 2},
    [378] = {2, 2},
    [379] = {2, 2},
    [380] = {2, 2},
    [381] = {2, 2},
    [382] = {2, 2},
    [383] = {2, 2},
    [384] = {2, 2},
    [385] = {2, 2},
    [386] = {2, 2},
    [387] = {2, 2},
    [388] = {2, 2},
    [389] = {2, 2},
    [390] = {2, 2},
    [391] = {2, 2},
    [392] = {2, 2},
    [393] = {2, 2},
    [394] = {2, 2},
    [395] = {2, 2},
    [396] = {2, 2},
    [397] = {2, 2},
    [399] = {2, 2},
    [400] = {1, 4},
    [401] = {1, 4},
    [402] = {2, 8},
    [403] = {1, 6},
    [404] = {2, 9},
    [405] = {2, 7},
    [406] = {4, 5},
    [407] = {4, 6},
    [408] = {2, 3},
    [409] = {1, 1},
    [410] = {3, 1},
    [411] = {2, 2},
    [412] = {1, 1},
    [413] = {1, 1},
    [414] = {1, 2},
    [415] = {1, 6},
    [416] = {2, 4},
    [417] = {2, 9},
    [418] = {2, 5},
    [419] = {1, 7},
    [420] = {2, 7},
    [421] = {4, 5},
    [422] = {4, 6},
    [423] = {3, 3},
    [424] = {1, 1},
    [425] = {3, 1},
    [426] = {2, 2},
    [427] = {1, 1},
    [428] = {1, 1},
    [429] = {1, 2},
    [430] = {1, 2},
    [431] = {1, 2},
    [432] = {2, 2},
    [433] = {1, 3},
    [434] = {1, 1},
    [435] = {2, 1},
    [436] = {1, 1},
    [437] = {1, 1},
    [438] = {1, 1},
    [439] = {1, 1},
    [440] = {1, 1},
    [441] = {1, 1},
    [442] = {1, 1},
    [443] = {1, 1},
    [444] = {1, 1},
    [445] = {1, 1},
    [446] = {1, 2},
    [447] = {2, 1},
    [448] = {1, 2},
    [449] = {2, 2},
    [450] = {3, 2},
    [451] = {2, 2},
    [452] = {2, 2},
    [453] = {2, 2},
    [454] = {2, 2},
    [455] = {1, 1},
    [456] = {1, 1},
    [457] = {1, 1},
    [458] = {1, 1},
    [459] = {1, 1},
    [460] = {1, 1},
    [461] = {1, 2},
    [462] = {3, 2},
    [463] = {1, 1},
    [464] = {2, 2},
    [465] = {1, 2},
    [466] = {1, 2},
    [467] = {1, 3},
    [468] = {2, 3},
    [469] = {2, 2},
    [470] = {2, 1},
    [471] = {1, 2},
    [472] = {2, 1},
    [473] = {3, 2},
    [474] = {2, 1},
    [475] = {1, 2},
    [476] = {1, 1},
    [477] = {1, 1},
    [478] = {2, 1},
    [479] = {2, 2},
    [480] = {2, 1},
    [481] = {1, 1},
    [482] = {1, 2},
    [483] = {2, 1},
    [484] = {1, 1},
    [485] = {2, 1},
    [486] = {2, 2},
    [487] = {1, 1},
    [488] = {1, 1},
    [489] = {1, 1},
    [490] = {1, 2},
    [491] = {1, 1},
    [492] = {1, 1},
    [493] = {2, 2},
    [494] = {2, 2},
    [495] = {2, 2},
    [496] = {2, 2},
    [497] = {2, 2},
    [498] = {1, 4},
    [499] = {3, 4},
    [500] = {2, 1},
    [501] = {2, 1},
    [502] = {2, 1},
    [503] = {2, 1},
    [504] = {2, 1},
    [505] = {2, 1},
    [506] = {2, 1},
    [507] = {2, 1},
    [508] = {2, 1},
    [509] = {2, 1},
    [510] = {2, 1},
    [511] = {2, 1},
    [512] = {2, 1},
    [513] = {2, 1},
    [514] = {2, 1},
    [515] = {2, 1},
    [516] = {2, 1},
    [517] = {2, 1},
    [518] = {2, 1},
    [519] = {2, 1},
    [520] = {2, 1},
    [521] = {2, 1},
    [522] = {2, 1},
    [523] = {2, 1},
    [524] = {2, 1},
    [525] = {2, 1},
    [526] = {2, 1},
    [527] = {2, 1},
    [528] = {2, 1},
    [529] = {2, 1},
    [530] = {2, 1},
    [531] = {2, 1},
    [532] = {2, 1},
    [533] = {2, 1},
    [534] = {2, 1},
    [535] = {2, 1},
    [536] = {2, 1},
    [537] = {2, 1},
    [538] = {2, 1},
    [539] = {2, 1},
    [540] = {2, 1},
    [541] = {2, 1},
    [542] = {2, 1},
    [543] = {2, 1},
    [544] = {2, 1},
    [545] = {2, 1},
    [546] = {2, 1},
    [547] = {2, 1},
    [548] = {2, 1},
    [549] = {2, 1},
    [550] = {2, 2},
    [551] = {2, 2},
    [552] = {2, 2},
    [553] = {2, 2},
    [554] = {1, 2},
    [555] = {1, 1},
    [556] = {1, 1},
    [557] = {1, 1},
    [558] = {1, 2},
    [559] = {1, 1},
    [560] = {1, 1},
    [561] = {1, 1},
    [562] = {1, 1},
    [563] = {1, 1},
    [564] = {1, 2},
    [565] = {1, 1},
    [566] = {1, 1},
    [567] = {1, 1},
    [568] = {1, 1},
    [569] = {1, 1},
    [570] = {1, 2},
    [571] = {1, 1},
    [572] = {1, 1},
    [573] = {1, 1},
    [574] = {1, 1},
    [575] = {1, 1},
    [576] = {1, 2},
    [577] = {1, 1},
    [578] = {1, 1},
    [579] = {1, 2},
    [580] = {2, 1}
}
