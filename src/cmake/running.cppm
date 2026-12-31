// Runs commands one after the other, and reads their output as it comes.
export module cmake.running;

import std;

import cmake.commands;
import cmake.output;
import cmake.source;
import cmake.types;

export namespace cmake {

/// Each request once the one before has worked. `tell` gets the output in pieces, on this thread. A program that can't
/// be started is an error in the output too.
[[nodiscard]] Outcome runAll(Source& source, const std::vector<Request>& requests,
                             const std::function<void(Read)>& tell, const std::stop_token& stop);

} // namespace cmake

module :private;

namespace cmake {

Outcome runAll(Source& source, const std::vector<Request>& requests, const std::function<void(Read)>& tell,
               const std::stop_token& stop) {
    using Clock = std::chrono::steady_clock;
    const Clock::time_point start = Clock::now();
    Outcome out;
    OutputReader reader;
    const auto give = [&](Read read) {
        for (const Problem& problem : read.problems)
            ++(problem.error ? out.errors : out.warnings);
        tell(std::move(read));
    };
    for (const Request& request : requests) {
        const std::string command = shown(commandOf(request));
        give(reader.command(command));
        Ended ended;
        try {
            ended = source.run(request, [&](std::string_view bytes) { give(reader.take(bytes)); }, stop);
        } catch (const std::runtime_error& error) {
            give(reader.take(std::format("CMake Error: {}\n", error.what())));
            ended.exitCode = -1;
            ended.stopped = stop.stop_requested();
        }
        give(reader.finish());
        out.exitCode = ended.exitCode;
        out.stopped = ended.stopped;
        if (ended.exitCode != 0 || ended.stopped) {
            out.failed = command;
            break;
        }
    }
    out.passed = out.failed.empty();
    out.seconds = std::chrono::duration<double>(Clock::now() - start).count();
    return out;
}

} // namespace cmake
