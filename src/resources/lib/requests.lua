-- The commands of the actions, as cmake:run() wants them. What an action needs first comes before it: a configure
-- where there are no build files yet, a build before a test.
local edits = require "lib.edits"
local kept = require "lib.kept"
local project = require "lib.project"

local s = kept.state
local M = {}

-- A Request of `action`: by the preset of `kind`, else by the build folder.
---@param place Place
local function request(place, action, kind)
    local preset = project.presetFor(place, kind)
    local build = project.build(place.folder)
    return {
        action = action, preset = preset and preset.name or "", folder = place.folder,
        config = project.config(place, preset), generator = build and build.generator or "",
    }
end

--- Whether the build folder has no build files yet.
---@param place Place
function M.isNew(place)
    local build = project.build(place.folder)
    return not build or not build.generated
end

---@param place Place
function M.configure(place, fresh)
    local out = { action = "configure", folder = place.folder, fresh = fresh or false }
    if place.preset then
        out.preset, out.sayFolder = place.preset.name, place.preset.folder == ""
    else
        local build, made = project.build(place.folder), project.made(place.folder)
        if fresh or not build or not build.configured then -- else the cache has all this
            local from = made or build or {}
            out.generator, out.platform = from.generator, made and made.platform
            out.buildType, out.define = from.buildType, made and table.move(made.define, 1, #made.define, 1, {})
        end
    end
    if place.folder == s.folder and edits.isAny() then
        local define, forget = edits.lists()
        out.define, out.forget = table.move(define, 1, #define, #(out.define or {}) + 1, out.define or {}), forget
    end
    return { out }
end

-- `requests` after what they need: the build files, and with `build` the targets, or {} for all of them.
local function after(place, build, requests)
    local out = M.isNew(place) and M.configure(place) or {}
    if build then table.move(M.buildOnly(place, build), 1, 1, #out + 1, out) end
    return table.move(requests, 1, #requests, #out + 1, out)
end

function M.buildOnly(place, targets)
    local out = request(place, "build", "build")
    out.targets, out.jobs, out.cleanFirst = targets, s.jobs, s.cleanFirst
    out.verbose, out.keepGoing = s.verbose, s.keepGoing
    return { out }
end

--- `targets`: their names; none: all.
---@param place Place
function M.build(place, targets) return after(place, nil, M.buildOnly(place, targets or {})) end

---@param place Place
function M.clean(place) return { request(place, "clean", "build") } end

--- `which`: { tests = names } or { onlyFailed = true }; without it all that the options let through.
---@param place Place
function M.test(place, which)
    local out = request(place, "test", "test")
    out.jobs, out.verbose = s.jobs, s.verbose
    if which and which.tests then
        out.tests = which.tests
    else
        out.matching, out.without, out.label = s.matching, s.without, s.label
        out.onlyFailed = which and which.onlyFailed or false
    end
    return after(place, s.buildFirst and {}, { out })
end

---@param place Place
function M.install(place)
    local out = {
        action = "install", folder = place.folder, config = project.configNow(),
        prefix = s.prefix, component = s.component, strip = s.strip,
    }
    return after(place, s.buildFirst and {}, { out })
end

---@param place Place
function M.package(place)
    local out = request(place, "package", "package")
    out.generator = "" -- the project's or the preset's
    return after(place, s.buildFirst and {}, { out })
end

function M.workflow(preset)
    return { { action = "workflow", preset = preset.name, folder = preset.folder } }
end

--- Builds a program and runs it.
---@param place Place
function M.run(place, target)
    local out = { action = "run", folder = place.folder, program = target.file, arguments = s.arguments[target.name] }
    return after(place, { target.name }, { out })
end

return M
