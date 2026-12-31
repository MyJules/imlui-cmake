-- The first view: presets, build folders, and what Enter and Space do with them.
local presets = require "lib.presets"
local steps = require "steps"

local function to(t, kind, name)
    steps.to(t, presets.cursor, function(row)
        return row.preset and row.preset.kind == kind and row.preset.name == name
    end)
end
local function toFolder(t, path)
    steps.to(t, presets.cursor, function(row) return row.folder and row.folder.path == path end)
end

test("all kinds of presets show, and the build folders", function(t)
    steps.start(t, 130, 36)
    for _, text in ipairs { "Configure presets 5", "Build presets 3", "Test presets 1", "Package presets 1",
                            "Workflow presets 1", "Build folders 2", "Debug with Ninja", "can't be used",
                            "Unix Makefiles Release", "3mo ago" } do
        steps.says(t, text)
    end
    -- What is in use is selected, with what it comes to beside it.
    expect(steps.current(t, "presets_list")):contains("* debug")
    for _, text in ipairs { "For everyday work", "Inherits          base", "WITH_TOOLS        ON",
                            "CC                clang" } do
        steps.says(t, text)
    end
    expect(steps.line(t, 2)):contains("debug  build/debug  Ninja Debug")
end)

test("Enter configures with a preset, and it is in use then", function(t)
    steps.start(t)
    to(t, "configure", "release")
    expect(steps.command(t)):eq(" $ cmake --preset release")
    steps.press(t, "Enter")
    expect(steps.ran()):eq("cmake --preset release")
    expect(steps.state.view):eq("output")
    steps.says(t, "Configure passed in")
    steps.says(t, "-- Generating done")
    expect(steps.line(t, 2)):contains("release  build/release  Ninja Release  configure ok")
    steps.press(t, "B")
    expect(steps.ran()):eq("cmake --build --preset release")
end)

test("Space takes a preset into use without running it", function(t)
    steps.start(t)
    to(t, "build", "docs")
    steps.press(t, "Space")
    expect(steps.ran()):eq("")
    expect(presets.isUsed(presets.cursor.item())):eq(true)
    steps.press(t, "B")
    expect(steps.ran()):eq("cmake --build --preset docs")
end)

test("a build preset is configured first where that wasn't done", function(t)
    steps.start(t)
    to(t, "build", "release")
    expect(steps.command(t)):eq(" $ cmake --preset release && cmake --build --preset release")
    steps.press(t, "Enter")
    expect(steps.ran()):eq("cmake --preset release; cmake --build --preset release")
end)

test("a preset that can't be used says why", function(t)
    steps.start(t, 130, 36)
    to(t, "configure", "arm")
    steps.says(t, "Its condition isn't met on this computer")
    steps.press(t, "Enter", "Space")
    expect(steps.ran()):eq("")
    expect(steps.kept.preset):eq("debug")
end)

test("a preset without a build folder gets one of its name", function(t)
    steps.start(t)
    to(t, "configure", "loose")
    steps.press(t, "Enter")
    expect(steps.ran()):eq("cmake --preset loose -B build/loose")
    -- The other kinds would have to know the folder from the preset, so it is said to them.
    steps.press(t, "B")
    expect(steps.ran()):eq("cmake --build build/loose")
end)

test("what writes outside of the build folder is asked about", function(t)
    steps.start(t)
    to(t, "package", "zip")
    steps.press(t, "Enter")
    steps.says(t, "The preset zip writes to packages.")
    expect(steps.ran()):eq("")
    steps.press(t, "Escape")
    expect(steps.ran()):eq("")
    steps.press(t, "Enter", "Enter")
    expect(steps.ran()):eq("cmake --build --preset debug; cpack --preset zip")
end)

test("a workflow preset runs as a whole", function(t)
    steps.start(t, 130, 36)
    to(t, "workflow", "ci")
    steps.says(t, "Steps")
    steps.press(t, "Enter")
    expect(steps.ran()):eq("cmake --workflow --preset ci")
    expect(steps.kept.preset):eq("debug")
end)

test("a build folder is taken into use, with its preset or without one", function(t)
    steps.start(t)
    toFolder(t, "build/old")
    steps.press(t, "Enter")
    expect(steps.line(t, 2)):contains(" build/old  Unix Makefiles Release")
    steps.press(t, "C")
    expect(steps.ran()):eq("cmake -S . -B build/old")
    steps.press(t, "F2")
    toFolder(t, "build/debug")
    steps.press(t, "Enter")
    expect(steps.kept.preset):eq("debug")
end)

test("a build folder is deleted after a question, and never without", function(t)
    steps.start(t)
    toFolder(t, "build/old")
    steps.press(t, "D")
    steps.says(t, "Delete this build folder?")
    steps.press(t, "Enter") -- Cancel has the keys
    expect(table.concat(fake:calls(), ";"):find "removeFolder"):eq(nil)
    steps.press(t, "D", "Tab", "Enter")
    expect(table.concat(fake:calls(), ";")):contains("removeFolder build/old")
    steps.settle(t)
    steps.saysNot(t, "Unix Makefiles")
end)

test("a folder that can't be deleted says why", function(t)
    steps.start(t)
    fake:fail("removeFolder", "Not all of build/debug could be deleted: in use")
    steps.press(t, "D", "Tab", "Enter")
    steps.settle(t)
    steps.says(t, "It isn't deleted")
    steps.says(t, "in use")
end)

test("a new build folder: its box says the command and runs it", function(t)
    steps.start(t)
    steps.press(t, "N")
    t:press("Ctrl+A")
    t:type("out\\here/")
    steps.settle(t)
    steps.says(t, "$ cmake -S . -B out/here -G Ninja -DCMAKE_BUILD_TYPE=Debug")
    local s = require "lib.new_folder".state
    s.generator = "Visual Studio 17 2022"
    s.define = "A=1 B=\"two words\""
    t:frames(3)
    steps.says(t, "Platform")
    steps.saysNot(t, "Build type")
    s.platform = "x64"
    steps.press(t, "Enter")
    expect(steps.ran()):eq("cmake -S . -B out/here -G \"Visual Studio 17 2022\" -A x64 -DA=1 \"-DB=two words\"")
    expect(steps.line(t, 2)):contains(" out/here  Visual Studio 17 2022 Debug")
    -- It is configured by now: the cache has the rest.
    steps.press(t, "C")
    expect(steps.ran()):eq("cmake -S . -B out/here")
    -- From the start all is said again, after a question.
    steps.press(t, "Shift+C")
    steps.says(t, "Configure from the start?")
    steps.press(t, "Enter")
    expect(steps.ran()):contains("--fresh -G \"Visual Studio 17 2022\" -A x64")
end)

test("a build folder that would be the project itself is refused", function(t)
    steps.start(t)
    steps.press(t, "N")
    local s = require "lib.new_folder".state
    for _, path in ipairs { ".", "", "..", "/work/sample", "./" } do
        s.path = path
        steps.press(t, "Enter")
        expect(steps.state.box, path):eq("folder")
    end
    s.path, s.define = "b", "oops"
    t:frames(3)
    steps.says(t, "oops isn't NAME=value")
    expect(steps.ran()):eq("")
end)

test("the search narrows the list", function(t)
    steps.start(t)
    steps.press(t, "Slash")
    t:type("rel")
    steps.settle(t)
    steps.says(t, "Configure presets 1")
    steps.says(t, "Build presets 1")
    steps.saysNot(t, "Workflow")
    steps.press(t, "Enter")
    expect(steps.current(t)):contains("release")
    steps.says(t, "with \"rel\"")
    steps.press(t, "Escape")
    steps.says(t, "Workflow presets 1")
    expect(steps.current(t)):contains("release") -- it stays selected
end)

test("presets that someone adds show by themselves", function(t)
    steps.start(t)
    t:waitUntil(function() return #fake:calls() == 0 end, 5000, "quiet")
    t:frames(5)
    fake:editPresets()
    t:waitUntil(function() return t:screen():find("added", 1, true) end, 9000, "the new preset")
    expect(steps.current(t)):contains("* debug")
end)

test("a click selects, and another one does what Enter does", function(t)
    steps.start(t)
    t:click { type = "Text", text = "release", index = 1 }
    steps.settle(t)
    expect(steps.current(t)):contains("release")
    expect(steps.ran()):eq("")
    t:click { type = "Text", text = "release", index = 1 }
    steps.settle(t)
    expect(steps.ran()):eq("cmake --preset release")
end)

test("what was in use the last time is in use again", function(t)
    steps.start(t)
    expect(steps.current(t)):contains("* release")
    expect(steps.line(t, 2)):contains("release  build/release  not configured")
    expect(steps.kept.jobs):eq(6)
    expect(steps.kept.config):eq("") -- of a wrong type in the file
    steps.kept.verbose = true
    t:quit()
    local saved = ui.storage.read "projects.lua"
    expect(saved):contains("verbose = true")
    expect(saved):contains("[\"/work/other\"]")
end)
