-- The box of a new build folder: one that is configured without a preset.
local box = require "lib.box"
local format = require "lib.format"
local kept = require "lib.kept"
local project = require "lib.project"
local requests = require "lib.requests"
local work = require "lib.work"

local s = state { path = "", generator = "", platform = "", buildType = "Debug", define = "" }
local M = { state = s }
local opened = false

M.BUILD_TYPES = { "Debug", "Release", "RelWithDebInfo", "MinSizeRel", { "None", value = "" } }

function M.open()
    if s.path == "" then
        s.path = "build"
        for i = 2, 99 do
            local folder = project.build(s.path)
            if not folder or not folder.exists then break end
            s.path = "build" .. i
        end
    end
    -- The first one is Ninja where it is installed. cmake's own choice may be one that knows no build type.
    local first = project.generators.value and project.generators.value[1]
    if not opened and first and first.found then s.generator = first.name end
    opened = true
    box.open "folder"
    folderPath:focus()
end

local function generator()
    for _, each in ipairs(project.generators.value or {}) do
        if each.name == s.generator then return each end
    end
end

function M.generators()
    local out = { { "cmake's own choice", value = "" } }
    for _, each in ipairs(project.generators.value or {}) do
        out[#out + 1] = { each.found and each.name or each.name .. " (its build tool wasn't found)", value = each.name }
    end
    return out
end

function M.platforms()
    local out = { { "Its default", value = "" } }
    local of = generator()
    for _, platform in ipairs(of and of.platforms or {}) do out[#out + 1] = platform end
    return out
end

function M.hasPlatforms() return #M.platforms() > 1 end
--- Whether the build type is chosen now, and not at each build.
function M.hasBuildType()
    local of = generator()
    return not of or not of.multiConfig
end

--- What is wrong with it, "" for nothing.
function M.problem()
    local path = format.folder(s.path)
    if path == "" then return "Name a folder" end
    if path == "." or path == cmake.root or path:find "^%.%.?$" then
        return "A build folder of its own keeps the project's folder clean"
    end
    for _, piece in ipairs(format.pieces(s.define)) do
        if not piece:find "^[%w_.+/-]+:?%w*=" then return ("%s isn't NAME=value"):format(piece) end
    end
    return ""
end

local function made()
    return {
        path = format.folder(s.path), generator = s.generator,
        platform = M.hasPlatforms() and s.platform or "",
        buildType = M.hasBuildType() and s.buildType or "", define = format.pieces(s.define),
    }
end

--- The command, as it would be run.
function M.command()
    if M.problem() ~= "" then return "" end
    local one = made()
    return cmake:commandLine { {
        action = "configure", folder = one.path, generator = one.generator, platform = one.platform,
        buildType = one.buildType, define = one.define,
    } }
end

function M.accept()
    if M.problem() ~= "" then return snackbar(M.problem()) end
    if work.isTaken() then return end
    box.close "folder"
    local one, folders = made(), {}
    for _, other in ipairs(raw(kept.state).folders) do
        if other.path ~= one.path then folders[#folders + 1] = other end
    end
    folders[#folders + 1] = one
    kept.state.folders = folders
    project.use(nil, one.path)
    s.path = ""
    work.start("configure", requests.configure(project.place()))
end

return M
