-- Deleting a build folder. It is asked about first; the C++ side refuses any folder that isn't a build folder of this
-- project.
local app = require "lib.app"
local kept = require "lib.kept"
local loader = require "lib.loader"
local presets = require "lib.presets"
local problem = require "lib.problem"
local project = require "lib.project"
local question = require "lib.question"
local work = require "lib.work"

local M = {}

--- The build folder that would be deleted: the selected one, else the one in use. nil for none that is there.
function M.folder()
    local row = app.state.view == "presets" and presets.cursor.item()
    local folder
    if row and not row.header then folder = presets.folderOf(row) else folder = project.build(kept.state.folder) end
    return folder and folder.exists and folder or nil
end

function M.start()
    local folder = M.folder()
    if not folder or work.isTaken() then return end
    question.ask {
        title = "Delete this build folder?",
        text = ("%s and all that is in it. The next configure and build make it again, from the start."):format(
            folder.path),
        answers = { { text = "Delete", run = function()
            snackbar("Deleting " .. folder.path .. "...")
            cmake:removeFolder(folder.path):next(function()
                project.forget(folder.path)
                loader.reloadAll()
                snackbar(folder.path .. " is deleted")
            end, function(message)
                loader.reloadAll()
                problem.show("It isn't deleted", tostring(message))
            end)
        end } },
    }
end

return M
