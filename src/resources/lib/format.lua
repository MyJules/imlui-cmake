-- Text for times, counts and names.
local M = {}

local DAY = 86400 -- seconds
local STEPS = { { 365 * DAY, "y" }, { 30 * DAY, "mo" }, { 7 * DAY, "w" }, { DAY, "d" }, { 3600, "h" }, { 60, "m" } }

--- How long ago a Unix time was: "5m ago".
function M.ago(time)
    local seconds = os.time() - time
    for _, step in ipairs(STEPS) do
        if seconds >= step[1] then return ("%d%s ago"):format(seconds // step[1], step[2]) end
    end
    return "now"
end

--- How long something took: "0.4 s", "12 s", "3 min 5 s".
function M.took(seconds)
    if seconds < 10 then return ("%.1f s"):format(seconds) end
    local whole = math.floor(seconds + 0.5)
    if whole < 60 then return whole .. " s" end
    return ("%d min %d s"):format(whole // 60, whole % 60)
end

--- A count with its noun: "1 file", "12 files".
function M.count(n, noun) return ("%d %s%s"):format(n, noun, n == 1 and "" or "s") end

--- "2 errors, 1 warning", "" for neither.
function M.problems(errors, warnings)
    local out = {}
    if errors > 0 then out[1] = M.count(errors, "error") end
    if warnings > 0 then out[#out + 1] = M.count(warnings, "warning") end
    return table.concat(out, ", ")
end

--- `text` in pieces, apart by spaces, with "quotes" around what has some.
function M.pieces(text)
    local out, piece, quoted = {}, nil, false
    for c in text:gmatch "." do
        if c == '"' then
            quoted, piece = not quoted, piece or ""
        elseif c:find "%s" and not quoted then
            out[#out + 1], piece = piece, nil
        else
            piece = (piece or "") .. c
        end
    end
    out[#out + 1] = piece
    return out
end

--- A folder as cmake is told it and as the app knows it: / between the folders, from the project's folder on.
function M.folder(text)
    text = text:match "^%s*(.-)%s*$":gsub("\\", "/")
    local root = cmake.root:gsub("/$", "") .. "/"
    if text:sub(1, #root) == root then text = text:sub(#root + 1) end
    text = text:gsub("/%./", "/"):gsub("^%./", "")
    return #text > 1 and text:gsub("/+$", "") or text
end

return M
