-- What is remembered of a project between runs: what is in use, the options, how the commands went. One file has all
-- projects, each by its folder.
local MOST = 50 -- projects

local DEFAULTS = {
    preset = "", folder = "", -- the configure preset and the build folder in use; "" for none
    uses = {},      -- the build, test and package preset last used with a configure preset: ["debug build"] = name
    folders = {},   -- build folders made without a preset: { path, generator, platform, buildType, define }
    results = {},   -- how an action went the last time: ["build/debug build"] = { passed, stopped, time, ... }
    arguments = {}, -- a program's, by target
    -- lib/options.lua's:
    config = "", jobs = 0, cleanFirst = false, verbose = false, keepGoing = false, buildFirst = true,
    matching = "", without = "", label = "",
    -- an install's:
    prefix = "", component = "", strip = false,
}

local all = savedState("projects.lua", {})
local M = {}

local function start()
    local saved = raw(all)[cmake.root] or {}
    local values = {}
    for name, default in pairs(DEFAULTS) do
        local value = saved[name]
        if type(value) ~= type(default) then value = type(default) == "table" and {} or default end
        values[name] = value
    end
    return values
end

local s = state(start())
M.state = s

local function save()
    local copy = { time = os.time() }
    for name in pairs(DEFAULTS) do copy[name] = raw(s)[name] end
    all[cmake.root] = copy
    local others = {}
    for root, project in pairs(raw(all)) do
        if root ~= cmake.root then others[#others + 1] = { root, project.time or 0 } end
    end
    table.sort(others, function(a, b) return a[2] > b[2] end)
    for i = MOST, #others do all[others[i][1]] = nil end
end
watch(s, "*", save)

--- Sets one entry of a table in it, or with nil takes it away.
function M.put(name, key, value)
    local copy = {}
    for k, v in pairs(raw(s)[name]) do copy[k] = v end
    copy[key] = value
    s[name] = copy
end

return M
