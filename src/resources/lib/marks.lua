-- Rows of a list that are marked with Space, to do something with several at once. They are known by their names.
local M = {}

---@param cursor RowCursor
---@param where fun(): any  what the list is of: with another one the marks are gone
function M.new(cursor, where)
    local s = state { names = {}, of = false }
    local marks = {}

    local function all() return s.of == where() and s.names or {} end

    function marks.isMarked(name) return all()[name] == true end
    function marks.isAny() return next(all()) ~= nil end
    function marks.clear() s.names = {} end

    --- Marks the current row, or takes its mark away, and goes on to the next one.
    function marks.toggle()
        local item = cursor.item()
        if not item then return end
        local copy = {}
        for name in pairs(all()) do copy[name] = true end
        copy[item.name] = not copy[item.name] or nil
        s.names, s.of = copy, where()
        cursor.move(1)
    end

    --- The names of the marked rows, sorted; without any, of the current one.
    function marks.names()
        local out = {}
        for name in pairs(all()) do out[#out + 1] = name end
        table.sort(out)
        local item = cursor.item()
        if #out == 0 and item then out[1] = item.name end
        return out
    end
    return marks
end

return M
