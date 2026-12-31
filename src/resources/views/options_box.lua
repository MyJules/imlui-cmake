-- The options of builds and tests.
local box = require "lib.box"
local kept = require "lib.kept"
local line = require "lib.line"
local look = require "lib.look"
local project = require "lib.project"
local dialog = require "views.dialog"

local s = kept.state

local function close() box.close "options" end

local function configs()
    local build = project.build(s.folder)
    local out = { { "The preset's, or the first", value = "" } }
    for _, config in ipairs(build and build.configs or {}) do out[#out + 1] = config end
    return out
end

-- Two fields beside each other.
local function pair(first, second) return Row { spacing = 2 * look.COLUMN, first, second } end

return dialog("options", {
    title = "Options", spacing = 0,
    Shortcut { "Tab", hint = "next", priority = line.priority "next" },
    TextField {
        id = "optionJobs", label = "Parallel jobs (empty: the build tool's own number)", inputType = "number",
        width = "fill", maxLength = 4, inputFilter = function(c) return c:match "%d" ~= nil end,
        text = function() return s.jobs > 0 and tostring(s.jobs) or "" end,
        onTextChanged = function(_, text) s.jobs = math.tointeger(tonumber(text)) or 0 end,
        onAccepted = close, onCanceled = close,
    },
    ComboBox { label = "Configuration", options = configs, value = bind(s, "config"), width = "fill",
               visible = function() return #configs() > 1 end },
    pair(Checkbox { "Clean first", checked = bind(s, "cleanFirst") },
         Checkbox { "Verbose", checked = bind(s, "verbose") }),
    pair(Checkbox { "Go on after errors", checked = bind(s, "keepGoing") },
         Checkbox { "Build before test and install", checked = bind(s, "buildFirst") }),
    TextField { label = "Only tests whose name matches", text = bind(s, "matching"), width = "fill",
                placeholderText = "A regular expression", onAccepted = close, onCanceled = close },
    TextField { label = "No tests whose name matches", text = bind(s, "without"), width = "fill",
                placeholderText = "A regular expression", onAccepted = close, onCanceled = close },
    TextField { label = "Only tests with a label that matches", text = bind(s, "label"), width = "fill",
                placeholderText = "A regular expression", onAccepted = close, onCanceled = close },
    actions = { Button { "Close", onClicked = close } },
})
