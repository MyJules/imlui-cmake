-- Changes of cache variables that wait for the next configure of the build folder in use.
local kept = require "lib.kept"

local s = state { values = {}, forgotten = {} } -- by name: the new value; true
local M = { state = s }

local function changed(all, name, value)
    local copy = {}
    for k, v in pairs(raw(all)) do copy[k] = v end
    copy[name] = value
    return copy
end

function M.set(name, value)
    s.values, s.forgotten = changed(s.values, name, value), changed(s.forgotten, name, nil)
end
function M.forget(name)
    s.values, s.forgotten = changed(s.values, name, nil), changed(s.forgotten, name, true)
end
function M.revert(name)
    s.values, s.forgotten = changed(s.values, name, nil), changed(s.forgotten, name, nil)
end
function M.clear() s.values, s.forgotten = {}, {} end

--- The new value of a variable, nil for none.
function M.value(name) return s.values[name] end
function M.isForgotten(name) return s.forgotten[name] == true end
function M.isAny() return next(s.values) ~= nil or next(s.forgotten) ~= nil end

function M.count()
    local count = 0
    for _ in pairs(s.values) do count = count + 1 end
    for _ in pairs(s.forgotten) do count = count + 1 end
    return count
end

--- For a Request: { "NAME=value" }, { "NAME" }.
function M.lists()
    local define, forget = {}, {}
    for name, value in pairs(s.values) do define[#define + 1] = name .. "=" .. value end
    for name in pairs(s.forgotten) do forget[#forget + 1] = name end
    table.sort(define)
    table.sort(forget)
    return define, forget
end

--- Leaves out what the cache has by now: a configure that failed keeps the values it was given.
function M.settle(entries)
    for _, entry in ipairs(entries) do
        if s.values[entry.name] == entry.value then M.revert(entry.name) end
    end
end

watch(kept.state, "folder", M.clear)

return M
