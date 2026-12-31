-- The tests of the build folder in use.
local app = require "lib.app"
local format = require "lib.format"
local kept = require "lib.kept"
local look = require "lib.look"
local project = require "lib.project"
local tests = require "lib.tests"
local details = require "views.details"
local pane = require "views.pane"
local pieces = require "views.pieces"
local row = require "views.row"

local list = { view = "tests", part = "list", cursor = tests.cursor }

local RESULT, TIME = 7, 9 -- columns
local WIDE = 60 -- columns of a list with room for the labels
local COLORS = { passed = "success", failed = look.bad, skipped = "warning", notRun = "warning" }

return {
    pane {
        view = "tests", part = "list", cursor = tests.cursor, loader = tests.tests, itemHeight = look.ROW,
        model = tests.rows, search = "Names and labels",
        delegate = function(test, index)
            local function run() return tests.runOf(test) end
            return row(list, index, {
                pieces.sign("+", function() return tests.marks.isMarked(test.name) end),
                Text { text = function() return tests.WORDS[run().result] end, width = RESULT * look.COLUMN,
                       color = function()
                           local color = COLORS[run().result]
                           return type(color) == "function" and color() or color
                       end },
                Text { test.name .. (test.disabled and " (disabled)" or ""), width = "fill",
                       color = test.disabled and "outline" or nil },
                Text { table.concat(test.labels, " "), color = look.special,
                       visible = function() return look.width("tests", "list") >= WIDE end },
                Text { text = function() return run().result ~= "unknown" and format.took(run().seconds) or "" end,
                       width = TIME * look.COLUMN, align = "end", color = "onSurfaceVariant" },
            })
        end,
        title = function() return kept.state.label ~= "" and "Tests, t runs those with a label" or "Tests" end,
        note = function()
            local all = #tests.all()
            if all == 0 then return "" end
            local counts = tests.counts()
            local out = {}
            if counts.failed > 0 then out[1] = counts.failed .. " failed" end
            if counts.passed > 0 then out[#out + 1] = counts.passed .. " passed" end
            out[#out + 1] = "of " .. all
            return table.concat(out, ", ")
        end,
        message = function()
            if #tests.rows() > 0 then return nil end
            if kept.state.folder == "" then return "No build folder yet", "Choose a preset in Presets (F2)." end
            if app.search.tests ~= "" then return "No match", "Esc ends the search." end
            local build = project.build(kept.state.folder)
            if not build or not build.generated then
                return "Not configured yet", "c configures; then the tests show."
            end
            return "The project has no tests",
                "It has some once its CMakeLists.txt calls enable_testing() and add_test()."
        end,
    },
    details("tests", "Test"),
}
