-- The first view: the presets of all kinds and the build folders, and what Enter does with one.
local app = require "lib.app"
local cursor = require "lib.cursor"
local format = require "lib.format"
local kept = require "lib.kept"
local memo = require "lib.memo"
local project = require "lib.project"
local question = require "lib.question"
local requests = require "lib.requests"
local work = require "lib.work"

local M = {}

local KINDS = { -- in the order they show
    { "configure", "Configure presets" }, { "build", "Build presets" }, { "test", "Test presets" },
    { "package", "Package presets" }, { "workflow", "Workflow presets" },
}

--- The list's rows: { header, count }, { preset } or { folder }.
M.rows = memo(function() return project.presets.value, project.folders.value, app.search.presets end,
    function(presets, folders)
        local out = {}
        local function add(title, rows)
            if #rows == 0 then return end
            out[#out + 1] = { header = title, count = #rows }
            table.move(rows, 1, #rows, #out + 1, out)
        end
        for _, kind in ipairs(KINDS) do
            local rows = {}
            for _, preset in ipairs(presets and presets.list or {}) do
                if preset.kind == kind[1] and app.matches("presets", preset.name .. " " .. preset.displayName) then
                    rows[#rows + 1] = { preset = preset }
                end
            end
            add(kind[2], rows)
        end
        local rows = {}
        for _, folder in ipairs(folders or {}) do
            if (folder.exists or project.made(folder.path)) and app.matches("presets", folder.path) then
                rows[#rows + 1] = { folder = folder }
            end
        end
        add("Build folders", rows)
        return out
    end)

M.cursor = cursor.row(M.rows, function(row)
    return row.folder and "folder " .. row.folder.path or row.preset.kind .. " " .. row.preset.name
end)

--- Whether a row is what is in use.
function M.isUsed(row)
    local s = kept.state
    if row.folder then return row.folder.path == s.folder end
    if row.preset.kind == "configure" then return row.preset.name == s.preset end
    if row.preset.kind == "workflow" then return false end
    local place = project.place()
    return place.preset ~= nil and project.presetFor(place, row.preset.kind) == row.preset
end

local placed = false
--- Goes to what is in use, once that is known.
function M.place()
    if placed or not project.folders.value then return end
    placed = true
    M.cursor.find(function(row) return not row.header and M.isUsed(row) end)
end

--- The build folder of a row, nil for none.
function M.folderOf(row)
    if row.folder then return row.folder end
    return project.build(project.placeOf(row.preset).folder)
end

local function requestsFor(preset)
    if preset.kind == "workflow" then return requests.workflow(preset) end
    return requests[preset.kind](project.placeOf(preset))
end

local function run(preset)
    if not preset.available then return snackbar(preset.why, { duration = 8000 }) end
    if work.isTaken() then return end
    project.usePreset(preset)
    local wanted = requestsFor(preset)
    local function start() work.start(preset.kind, wanted) end
    if preset.outside == "" then return start() end
    question.ask {
        title = "Write outside of the build folder?", first = 1,
        text = ("The preset %s writes to %s.\n\n%s"):format(preset.name, preset.outside, cmake:commandLine(wanted)),
        answers = { { text = "Run it", run = start } },
    }
end

local function use(row)
    if row.folder then
        for _, preset in ipairs(project.presets.value and project.presets.value.list or {}) do
            if preset.kind == "configure" and preset.available and project.folderOf(preset) == row.folder.path then
                return project.use(preset)
            end
        end
        return project.use(nil, row.folder.path)
    end
    if not row.preset.available then return snackbar(row.preset.why, { duration = 8000 }) end
    project.usePreset(row.preset)
end

--- Takes the selected preset or build folder into use.
function M.use()
    local row = M.cursor.item()
    if row then use(row) end
end

--- What Enter does with the selected row (lib/actions.lua).
---@return Main?
function M.main()
    local row = M.cursor.item()
    if not row or row.header then return nil end
    if row.folder then return { hint = "use", run = function() use(row) end } end
    local preset = row.preset
    return { hint = preset.kind == "workflow" and "run" or preset.kind, run = function() run(preset) end,
             requests = preset.available and requestsFor(preset) or nil }
end

local function add(rows, label, value, color)
    if value and value ~= "" then rows[#rows + 1] = { label = label, value = value, color = color } end
end

local function presetDetails(preset)
    local rows = { { title = preset.displayName ~= "" and preset.displayName or preset.name } }
    if preset.description ~= "" then rows[#rows + 1] = { text = preset.description } end
    if not preset.available then rows[#rows + 1] = { text = preset.why, color = "error" } end
    add(rows, "Name", preset.name)
    add(rows, "From", preset.file)
    add(rows, "Inherits", table.concat(preset.inherits, ", "))
    if preset.kind == "configure" and preset.folder == "" then
        add(rows, "Build folder", project.folderOf(preset) .. " (the preset names none)")
    end
    add(rows, "Writes to", preset.outside, "warning")
    local group = ""
    for _, field in ipairs(preset.fields) do
        if field.group ~= group then
            group = field.group
            rows[#rows + 1] = { heading = group }
        end
        add(rows, field.name, field.value ~= "" and field.value or "(empty)")
    end
    return rows
end

local function folderDetails(folder)
    local rows = { { title = folder.path } }
    if not folder.configured then
        rows[#rows + 1] = { text = "Not configured yet: c does it.", color = "warning" }
        local made = project.made(folder.path)
        if made then
            add(rows, "Generator", made.generator)
            add(rows, "Platform", made.platform)
            add(rows, "Build type", made.buildType)
            add(rows, "Variables", table.concat(made.define, " "))
        end
        return rows
    end
    if not folder.generated then
        rows[#rows + 1] = { text = "Its last configure failed: there are no build files.", color = "warning" }
    end
    add(rows, "Generator", folder.generator)
    add(rows, folder.multiConfig and "Configurations" or "Build type",
        folder.multiConfig and table.concat(folder.configs, ", ") or folder.buildType)
    add(rows, "Configured", folder.time > 0 and format.ago(folder.time) or "")
    add(rows, "Install folder", folder.prefix)
    add(rows, "Has", table.concat({ folder.tests and "tests" or nil, folder.packs and "packages" or nil }, ", "))
    return rows
end

--- What is known of the selected row, for views/details.lua.
M.details = memo(function() return M.cursor.item(), project.folders.value end, function(row)
    if not row or row.header then return {} end
    return row.preset and presetDetails(row.preset) or folderDetails(row.folder)
end)

return M
