local game = dofile(FS.PathJoin("Scripts", "Launcher", "amber", "_game.lua"))

game.key         = "AMBERBETA"
game.title       = "Amber Island Beta"
game.scriptsPath = FS.PathJoin("Scripts", "Launcher", "amber")

return game
