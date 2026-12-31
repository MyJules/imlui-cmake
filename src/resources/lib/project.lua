-- The project: its presets and build folders, and which of them are in use.
local kept = require "lib.kept"
local loader = require "lib.loader"

local s = kept.state
local M = {}

--- What commands are for.
---@class Place
---@field preset any  a configure preset, nil for none
---@field folder string  the build folder, "" for none
---@field uses table<string, string>  presets of other kinds to take, by kind; the others are as they were used last

local function list(value) return value and value.list or {} end

--- A preset by its kind and name, nil for none.
function M.find(kind, name)
    for _, preset in ipairs(list(M.presets.value)) do
        if preset.kind == kind and preset.name == name then return preset end
    end
end

--- Where a configure preset builds: one that doesn't say it gets a folder of its name.
function M.folderOf(preset) return preset.folder ~= "" and preset.folder or "build/" .. preset.name end

--- What cmake knows of a build folder, nil for one that isn't listed.
function M.build(path)
    for _, folder in ipairs(M.folders.value or {}) do
        if folder.path == path then return folder end
    end
end

--- A build folder that was made here without a preset, as kept.state.folders has it.
function M.made(path)
    for _, made in ipairs(s.folders) do
        if made.path == path then return made end
    end
end

local function known()
    local out, seen = {}, {}
    local function add(path)
        if path ~= "" and not seen[path] then out[#out + 1], seen[path] = path, true end
    end
    for _, preset in ipairs(list(M.presets.value)) do
        if preset.kind == "configure" and preset.available then add(M.folderOf(preset)) end
    end
    for _, made in ipairs(s.folders) do add(made.path) end
    add(s.folder)
    return out
end

--- Takes a configure preset, or without one a build folder, into use.
function M.use(preset, folder)
    s.preset = preset and preset.name or ""
    s.folder = preset and M.folderOf(preset) or folder
end

-- What is in use at the start, or once that has gone: what was configured last, else the first preset.
local function choose()
    local preset = s.preset ~= "" and M.find("configure", s.preset)
    if preset then return M.use(preset) end
    if s.preset ~= "" and M.presets.value and M.presets.value.problem ~= "" then return end -- it can't be read now
    local folder = s.folder ~= "" and M.build(s.folder)
    if folder and s.preset == "" and (folder.exists or M.made(s.folder)) then return end
    s.preset, s.folder = "", ""
    local newest
    for _, each in ipairs(M.folders.value or {}) do
        if each.configured and (not newest or each.time > newest.time) then newest = each end
    end
    local first
    for _, each in ipairs(list(M.presets.value)) do
        if each.kind == "configure" and each.available then
            if newest and M.folderOf(each) == newest.path then return M.use(each) end
            first = first or each
        end
    end
    if first then M.use(first) elseif newest then M.use(nil, newest.path) end
end

M.info = loader.new {
    key = function() return "info" end, ask = function() return cmake:info() end, rare = true,
}
M.presets = loader.new {
    key = function() return "presets" end, ask = function() return cmake:presets() end, rare = true,
}
M.folders = loader.new {
    key = function()
        if not M.presets.value and not M.presets.error then return nil end
        return table.concat(known(), "\0")
    end,
    ask = function() return cmake:folders(known()) end,
    done = choose,
}
M.generators = loader.new { -- for the box of a new build folder
    key = function() return M.info.value and M.info.value.problem == "" and "generators" or nil end,
    ask = function() return cmake:generators() end, rare = true,
}

--- Why nothing can be done, "" for nothing.
function M.problem() return M.info.value and M.info.value.problem or "" end

--- What is in use.
---@return Place
function M.place()
    return { preset = s.preset ~= "" and M.find("configure", s.preset) or nil, folder = s.folder, uses = {} }
end

local function used(preset, kind) return preset.name .. " " .. kind end

--- The preset of a kind that goes with the place's configure preset; nil for none: then the build folder is said.
---@param place Place
function M.presetFor(place, kind)
    -- cmake wants to know the build folder from the preset.
    if not place.preset or place.preset.folder == "" then return nil end
    local name = place.uses[kind] or s.uses[used(place.preset, kind)]
    local first
    for _, preset in ipairs(list(M.presets.value)) do
        if preset.kind == kind and preset.available and preset.configurePreset == place.preset.name then
            if preset.name == name then return preset end
            first = first or preset
        end
    end
    return first
end

--- Takes a preset of any kind into use, with its configure preset.
function M.usePreset(preset)
    local configure = preset.kind == "configure" and preset or M.find("configure", preset.configurePreset)
    if configure then M.use(configure) end
    if configure and preset.kind ~= "configure" and preset.kind ~= "workflow" then
        kept.put("uses", used(configure, preset.kind), preset.name)
    end
end

--- The place of a preset of any kind.
---@return Place
function M.placeOf(preset)
    local configure = preset.kind == "configure" and preset or M.find("configure", preset.configurePreset)
    return { preset = configure, folder = configure and M.folderOf(configure) or preset.folder,
             uses = { [preset.kind] = preset.name } }
end

local function has(all, one)
    for _, each in ipairs(all) do
        if each == one then return true end
    end
    return false
end

--- The configuration to say, of a generator that has several in one build folder; "" for none. `preset`: of the kind
--- the command is of, which may have one.
---@param place Place
function M.config(place, preset)
    local build = M.build(place.folder)
    if not build or not build.multiConfig then return "" end
    if has(build.configs, s.config) then return s.config end
    if preset and preset.config ~= "" then return "" end
    return build.configs[1] or ""
end

--- The configuration that is worked with, whoever says it.
function M.configNow()
    local place = M.place()
    local preset = M.presetFor(place, "build")
    local said = M.config(place, preset)
    return said == "" and preset and preset.config or said
end

--- Forgets a build folder that was deleted.
function M.forget(path)
    local others, results = {}, {}
    for _, made in ipairs(raw(s).folders) do
        if made.path ~= path then others[#others + 1] = made end
    end
    for key, result in pairs(raw(s).results) do
        if key:sub(1, #path + 1) ~= path .. " " then results[key] = result end
    end
    s.folders, s.results = others, results
end

--- How an action went the last time, nil for never.
function M.result(folder, action) return s.results[folder .. " " .. action] end

return M
