-- How the screen is shared, in columns and rows of characters, and the colors the theme has no role for.
local app = require "lib.app"

local M = { COLUMN = 8, ROW = 16 } -- dp: the size of a character, for the places where the UI wants dp

local FILE = "look.lua"
local theme = themeState { dark = ui.storage.read(FILE) ~= "light" }

function M.switchTheme()
    theme.dark = not theme.dark
    ui.storage.write(FILE, theme.dark and "dark" or "light")
end

local function pair(dark, light) return function() return isDark() and dark or light end end
M.bad = pair("#F7768E", "#B32046")
M.special = pair("#7DCFFF", "#00677D")

function M.columns() return window.width // M.COLUMN end

function M.rows() return window.height // M.ROW end

--- Whether there is room for empty lines between the parts.
function M.roomy() return M.rows() >= 20 end

--- The width of a box over the screen, and what its border leaves of it.
function M.boxColumns() return math.min(82, M.columns() - 2) end
function M.boxRoom() return M.boxColumns() - 8 end
--- The most rows it may have.
function M.boxRows() return M.rows() * 9 // 10 end

local WIDE = 110
local GAP = 3 -- between two parts, with the line in it
-- The first part's share of a wide screen.
local SHARE = { presets = 0.55, targets = 0.55, tests = 0.5, cache = 0.6, output = 0.64 }

function M.isWide() return M.columns() >= WIDE end

--- Whether a part shows: the one with the keys, on a wide screen both.
function M.shows(view, part) return app.state.view == view and (M.isWide() or app.state[view] == part) end

--- A part's width in characters.
function M.width(view, part)
    if not M.isWide() then return M.columns() end
    local left = math.floor(M.columns() * SHARE[view])
    return part == app.PARTS[view][1] and left or M.columns() - left - GAP
end

return M
