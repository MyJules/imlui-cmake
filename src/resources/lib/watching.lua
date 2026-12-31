-- What is changed elsewhere, in an editor or another terminal, shows by itself: cmake:signs() is asked now and then,
-- and what its answer says is others is read again.
local kept = require "lib.kept"
local loader = require "lib.loader"
local project = require "lib.project"
local work = require "lib.work"

local EVERY = 2000 -- ms from an answer to the next question
local SHARE = 10   -- times what the answer took, if that is longer: a slow disk isn't kept busy

local M = {}

local known, folder -- the last signs, and the build folder they are of; nil after an action, which changes them itself

local function compare(signs, of)
    local before, same = known, folder == of
    known, folder = signs, of
    if not before then return end
    if signs.presets ~= before.presets then project.presets.stale = true end
    if signs.presets ~= before.presets or same and signs.folder ~= before.folder then loader.reloadAll() end
end

local function ask()
    local began, of = ui.time(), kept.state.folder
    local function goOn() setTimeout(ask, math.max(EVERY, (ui.time() - began) * 1000 * SHARE)) end
    if work.isRunning() then
        known = nil
        return goOn()
    end
    cmake:signs(of):next(function(signs)
        if not work.isRunning() then compare(signs, of) end
        goOn()
    end, goOn)
end

M.start = ask

return M
