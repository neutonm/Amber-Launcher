local files = {
  {src = "Assets/xmapicons.ICONS.LOD",      dst = "Data/xmapicons.ICONS.LOD",              autoclear = true},
  {src = "Assets/xmapicons.ICONS.hard.LOD", dst = "Data/Warrior/xmapicons.ICONS.hard.LOD", autoclear = true},
}
local suffixes = {all = "", shops = "2", teachers = "3"}

return {
  id          = "extramapicons",
  games       = {"AMBER", "AMBERBETA"},
  name        = "Extra Map Icons",
  version     = "1.1.0",
  website     = "https://mightandmagicmod.com",
  author      = "Henrik Chukhran",
  category    = {"interface", "qol"},
  impact      = "minor",
  description = [[
This mod refreshes world map by replacing the base texture with a icon-rich version: shops, teachers, and dungeons are marked, making navigation faster and easier without changing core gameplay.
  ]],
  install = files,

  onApply = function(ctx)
    local suffix = suffixes[ctx.options.markers] or ""
    -- Forced installs already copied the default pair.
    if ctx.force and suffix == "" then return true end
    for _, file in ipairs(files) do
      local src = file.src:gsub("xmapicons", "xmapicons"..suffix)
      local ok, err = ctx.copy(src, file.dst)
      if not ok then return nil, err end
    end
    return true
  end,

  options = {
    {
      id       = "markers",
      title    = "Map icons:",
      tooltip  = "Choose map markers for shops, teachers, or all locations.",
      type     = UIWIDGET.RADIO,
      optTitle = {"Shops", "Teachers", "Everything"},
      values   = {"shops", "teachers", "all"},
      default  = "all"
    }
  }
}
