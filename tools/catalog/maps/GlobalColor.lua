-- SPDX-License-Identifier: GPL-3.0-or-later
-- GlobalColor: retail's named interface colours (NORMAL_FONT_COLOR...): the Lua constant's name and its colour, ARGB. Not
-- required.
return {
    table = "GlobalColor",
    layout = 0x760E0516, -- 12.1.7
    required = false,
    file = "DBFilesClient\\globalcolor.db2",
    fields = {
        { "LuaConstantName", "luaConstantName", "string" },
        { "Color", "color", "value" },
    },
}
