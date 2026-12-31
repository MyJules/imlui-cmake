# imlui cmake, in a terminal

![The presets of a project with what the selected one sets, and at the bottom the command that Enter runs](docs/presets.png)

CMake without having to remember its commands: a project's presets, targets, tests and cache as lists, driven by single
keys. The command that a key runs always shows above the keys, and `y` copies it.

- **Presets**: configure, build, test, package and workflow presets, with what each one resolves to and why one can't be
  used here.
- **Without presets**: a new build folder with a generator, a platform, a build type and variables you choose.
- **Build**: everything or chosen targets, with the number of jobs, the configuration, clean first, verbose; run a
  program, with arguments too.
- **Test**: all, chosen ones, by name or label, or only those that failed; the result, time and output of each.
- **Cache**: the variables with their help; change, add and unset them, then configure.
- **Output**: live, with errors and warnings marked and listed; a compiler's crash is one error, with the file it was
  at. The last output of each action is kept.
- **Install and package**, a configure from the start, clean, and stopping what runs.
- **Careful**: what deletes or installs asks first. The project's own files are never changed.

```sh
imlui_cmake             # the CMake project in the current folder
imlui_cmake ~/code/app  # the one in this folder
```

![The tests with their results, and the output of the selected one](docs/tests.png)

## Install

It needs [CMake](https://cmake.org) in `PATH`: 3.25 or newer for all of it, as workflow presets came with that. The
downloads are on the [Releases](https://github.com/MyJules/imlui-cmake/releases/latest) page.

**Windows** 10 (1809 or newer) and 11, 64-bit: run `imlui-cmake-<version>-windows-x64-setup.exe`. It isn't signed, so
Windows may show "Windows protected your PC": choose **More info**, then **Run anyway**. It needs no administrator. The
zip has the same program without a setup.

**Linux**, any 64-bit x86 system:

```sh
sudo apt install ./imlui-cmake_<version>_amd64.deb       # Debian, Ubuntu
sudo dnf install ./imlui-cmake-<version>-1.x86_64.rpm    # Fedora
```

Elsewhere, or without root: unpack `imlui-cmake-<version>-linux-x64.tar.gz` and run `bin/imlui_cmake` in its folder.

Then type `imlui_cmake` in a project's folder. On Windows a folder's right-click menu has **Open in imlui cmake** too.

## Keys

`?` shows all of them in the app, and the last line shows those that work where you are. The mouse works too.

| Key | Does |
|---|---|
| F2, F3, F4, F7, F8 (1 to 5) | Presets, Targets, Tests, Cache, Output |
| Arrows (k, j), Page Up, Page Down, Home, End | Move |
| Enter | Do what the line above the keys says |
| Space | Presets: take it into use without running it. Targets, Tests: mark several for Enter |
| Esc, Tab | One step back, from the output to the view it was opened from. The next part of the screen |
| / | Search the list |
| y | Copy the command |
| F5, F6 | Read everything again. Light or dark |
| Ctrl+Q | Quit |

On the preset or the build folder in use, which is marked with `*`:

| Key | Does |
|---|---|
| c, C | Configure. From the start, without the old cache |
| b | Build |
| t, T | Build and test. Only the tests that failed |
| i | Install: asks where to |
| p | Make the packages |
| x | Clean |
| s | Stop what runs, and all that it started |
| o | Options: jobs, configuration, clean first, verbose, which tests |

In the views:

| Key | Does |
|---|---|
| n, d | Presets: a new build folder. Delete the selected one |
| r, R | Targets: run the program. Run it with arguments |
| l | Tests: choose a label |
| Enter, u, r | Cache: change the variable, unset it, forget the change. `c` applies the changes |
| n, a | Cache: a new variable. Show the advanced ones |
| n, N | Output: the next and the previous error or warning |
| ], [ | Output: the last output of the other actions |
| h, l | Output: sideways |
| Y | Output: copy the error or warning |

## Good to know

- What a build needs comes first by itself: a configure where there is none yet, a build before the tests and an
  install. The options turn the latter off.
- A variable that the preset sets goes back to the preset's value with the next configure. To keep a change, make it in
  the preset. The Cache says so of each.
- The targets come from CMake's file API, which answers in a configure. A folder that was configured outside the app
  shows them after one configure here.
- A preset without a `binaryDir` is built in `build/<its name>`.
- What was in use, the options and the last results are remembered for each project, in imlui's folder for app data
  and not in the project.

## What it leaves out

- Editing `CMakeLists.txt` and preset files, making a new project, and opening an editor at an error.
- `cmake --trace`, the debugger, profiling, `--graphviz`, `cmake -P` scripts and sending results to CDash.
- Searching in the output.
- Input for what runs: a program that asks for some gets none. Run it in a terminal of its own.
- Setting up a compiler's environment. Ninja with MSVC's `cl` needs the app started in a developer prompt.
- Vendor macros (`$vendor{...}`) in presets: CMake leaves them to an IDE.

## Limits

- Of an output the last 20,000 lines are kept, 2,000 characters of a line and the first 1,000 errors and warnings; of
  one test 2,000 lines. The app says where something is left out.
- A stop ends the compiler at once, so a half-written file may stay in the build folder. A clean build helps then.
- macOS is untested.

## Building

It takes clang, CMake 4.5 or newer and Ninja, and on Windows the Windows SDK and MSVC's standard library too, on Linux
libc++ with its module source, as the LLVM release archives have it. imlui is the submodule `vendor/imlui`.

```sh
git submodule update --init
cmake --preset clang-debug    # on Linux: clang-linux-debug
cmake --build --preset clang-debug
build/clang-debug/bin/imlui_cmake
```

A debug build reads `src/resources/` from the source tree: save a script and the running app reloads. `clang-ship` makes
one standalone executable; the other presets are in `CMakePresets.json`.

The downloads are made with CPack, on Windows a zip and, when [Inno Setup 6](https://jrsoftware.org/isinfo.php) is
installed, the setup program. They go to `build/package/`, named by the version in `CMakeLists.txt`:

```sh
cmake --preset clang-ship
cmake --build --preset clang-ship
cpack --preset clang-ship
```

On Linux it is the same with `clang-linux-ship`: a deb, an archive, and an rpm when `rpmbuild` is installed.

`ctest --preset clang-debug` runs the tests: of the CMake side on fixed text, of the screens over a made-up CMake
(`tests/ui`), and a few over the real one, on small projects they make in the temporary folder.

- `src/resources/`: the whole screen, in Lua. `lib/keys.lua` has every key.
- `src/cmake/`: the C++ behind the Lua global `cmake`. `source.cppm` has the calls, `cmake_program.cppm` answers them
  with the real CMake, `commands.cppm` writes the command lines.
- `package/`: the setup program, the zip and the Linux packages.
- `src/wrap/`: running a program and taking its output, and the console the app runs in.

## License

[MIT](LICENSE).
