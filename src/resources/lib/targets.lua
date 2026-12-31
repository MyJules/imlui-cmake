-- The targets of the build folder in use.
local app = require "lib.app"
local cursor = require "lib.cursor"
local kept = require "lib.kept"
local loader = require "lib.loader"
local memo = require "lib.memo"
local marks = require "lib.marks"
local project = require "lib.project"
local requests = require "lib.requests"
local work = require "lib.work"

local M = {}

M.targets = loader.new {
    key = function()
        local folder = kept.state.folder
        return project.build(folder) and folder .. "\0" .. project.configNow() or nil
    end,
    ask = function() return cmake:targets(kept.state.folder, project.configNow()) end,
}

local function all() return M.targets.value and M.targets.value.list or {} end

M.rows = memo(function() return M.targets.value, app.search.targets end, function()
    local out = {}
    for _, target in ipairs(all()) do
        if app.matches("targets", target.name .. " " .. target.type .. " " .. target.folder) then
            out[#out + 1] = target
        end
    end
    return out
end)

M.cursor = cursor.row(M.rows, function(item) return item.name end)
M.marks = marks.new(M.cursor, function() return M.targets.valueKey end)

--- The components an install can be of.
function M.components() return M.targets.value and M.targets.value.components or {} end

--- What Enter does (lib/actions.lua): builds the marked targets, or the selected one.
---@return Main?
function M.main()
    local names = M.marks.names()
    if #names == 0 then return nil end
    local wanted = requests.build(project.place(), names)
    return { hint = "build", requests = wanted, run = function() work.start("build", wanted) end }
end

--- The selected target if it is a program, else nil.
function M.program()
    local target = M.cursor.item()
    return target and target.runs and target.file ~= "" and target or nil
end

--- Builds the selected program and runs it.
function M.run()
    local target = M.program()
    if not target then return snackbar "Only a program can be run" end
    work.start("run", requests.run(project.place(), target))
end

M.details = memo(function() return M.cursor.item(), kept.state.arguments end, function(target, arguments)
    if not target then return {} end
    local rows = { { title = target.name } }
    local function add(label, value)
        if value and value ~= "" then rows[#rows + 1] = { label = label, value = value } end
    end
    add("Type", target.type)
    add("File", target.file)
    add("Defined in", target.place)
    add("Source files", tostring(target.sources))
    add("Arguments", arguments[target.name])
    if #target.needs > 0 then rows[#rows + 1] = { heading = "Needs" } end
    for _, name in ipairs(target.needs) do rows[#rows + 1] = { text = name } end
    return rows
end)

return M
