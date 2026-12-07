#include "optiq/cpp/toolchain.hpp"

#include <chrono>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <vector>

#include "optiq/cpp/backend.hpp"

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace optiq::cpp {
namespace {

std::wstring quoteWindowsArgument(const std::wstring& value) {
    std::wstring quoted = L"\"";
    std::size_t slashes = 0;
    for (wchar_t ch : value) {
        if (ch == L'\\') { ++slashes; continue; }
        if (ch == L'"') {
            quoted.append(slashes * 2 + 1, L'\\');
            quoted.push_back(ch);
            slashes = 0;
            continue;
        }
        quoted.append(slashes, L'\\');
        slashes = 0;
        quoted.push_back(ch);
    }
    quoted.append(slashes * 2, L'\\');
    quoted.push_back(L'"');
    return quoted;
}

#ifdef _WIN32
std::wstring widen(const std::string& value) {
    if (value.empty()) return {};
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                                         static_cast<int>(value.size()), nullptr, 0);
    if (size <= 0) throw std::runtime_error("toolchain: unable to convert process argument to UTF-16");
    std::wstring result(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                        static_cast<int>(value.size()), result.data(), size);
    return result;
}

int runProcess(const std::vector<std::string>& args, std::string& detail) {
    if (args.empty()) throw std::runtime_error("toolchain: empty command");
    std::wstring command;
    for (const auto& arg : args) {
        if (!command.empty()) command.push_back(L' ');
        command += quoteWindowsArgument(widen(arg));
    }
    std::vector<wchar_t> mutableCommand(command.begin(), command.end());
    mutableCommand.push_back(L'\0');
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(nullptr, mutableCommand.data(), nullptr, nullptr, TRUE,
                        0, nullptr, nullptr, &startup, &process)) {
        const DWORD error = GetLastError();
        std::ostringstream text;
        text << "CreateProcessW failed with Windows error " << error;
        detail = text.str();
        return -1;
    }
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD status = 1;
    GetExitCodeProcess(process.hProcess, &status);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return static_cast<int>(status);
}
#else
int runProcess(const std::vector<std::string>& args, std::string& detail) {
    std::vector<char*> argv;
    argv.reserve(args.size() + 1);
    for (const auto& arg : args) argv.push_back(const_cast<char*>(arg.c_str()));
    argv.push_back(nullptr);
    pid_t child = 0;
    const int spawnStatus = posix_spawnp(&child, argv[0], nullptr, nullptr, argv.data(), environ);
    if (spawnStatus != 0) {
        detail = std::error_code(spawnStatus, std::generic_category()).message();
        return -1;
    }
    int status = 0;
    if (waitpid(child, &status, 0) < 0) {
        detail = "waitpid failed";
        return -1;
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128;
}
#endif

std::filesystem::path temporaryAssemblyPath(const std::filesystem::path& output) {
    const auto directory = output.has_parent_path() ? output.parent_path() : std::filesystem::current_path();
    const auto ticks = std::chrono::steady_clock::now().time_since_epoch().count();
    return directory / (output.stem().string() + ".optiq-" + std::to_string(ticks) + ".s");
}

} // namespace

void writeAssemblyFile(const TacProgram& program, const std::filesystem::path& output,
                       const std::string& sourceName) {
    const auto assembly = emitWindowsX64Assembly(program, BackendOptions{sourceName});
    if (output.has_parent_path()) std::filesystem::create_directories(output.parent_path());
    std::ofstream file(output, std::ios::binary | std::ios::trunc);
    if (!file) throw std::runtime_error("unable to create assembly output '" + output.string() + "'");
    file << assembly;
    if (!file) throw std::runtime_error("failed while writing assembly output '" + output.string() + "'");
}

void buildWindowsExecutable(const TacProgram& program, const std::filesystem::path& output,
                            const std::string& driver, const std::string& sourceName) {
#ifndef _WIN32
    (void)program; (void)output; (void)driver; (void)sourceName;
    throw std::runtime_error("toolchain: executable generation targets Windows x86-64 and requires a native MinGW-w64 environment");
#else
    if (driver.empty()) throw std::runtime_error("toolchain: compiler driver path is empty");
    bool hasMain = false;
    bool mainHasParameters = false;
    bool insideMain = false;
    for (const auto& instruction : program.instructions) {
        if (instruction.kind == TacInstructionKind::FunctionBegin && instruction.function == "main") {
            hasMain = true;
            insideMain = true;
            if (instruction.type != Type::intType())
                throw std::runtime_error("toolchain: executable entry point main must return int");
        } else if (instruction.kind == TacInstructionKind::FunctionEnd && insideMain) {
            insideMain = false;
        } else if (insideMain && instruction.kind == TacInstructionKind::Declare &&
                   instruction.operation == "parameter") {
            mainHasParameters = true;
        }
    }
    if (!hasMain) throw std::runtime_error("toolchain: no defined int main() entry point was found");
    if (mainHasParameters) throw std::runtime_error("toolchain: this subset supports executable entry point int main() without parameters");
    if (output.has_parent_path()) std::filesystem::create_directories(output.parent_path());
    const auto assemblyPath = temporaryAssemblyPath(output);
    writeAssemblyFile(program, assemblyPath, sourceName);
    std::string detail;
    const int status = runProcess({driver, "-static-libgcc", "-static-libstdc++", "-o",
                                   output.u8string(), assemblyPath.u8string()}, detail);
    if (status < 0) {
        throw std::runtime_error("toolchain: unable to start MinGW compiler driver '" + driver + "': " +
                                 detail + ". Install MinGW-w64 and add g++ to PATH, or pass --driver <path>. Assembly retained at '" + assemblyPath.string() + "'.");
    }
    if (status != 0) {
        throw std::runtime_error("toolchain: compiler driver exited with status " + std::to_string(status) +
                                 "; assembly retained at '" + assemblyPath.string() + "'");
    }
    std::error_code ignored;
    std::filesystem::remove(assemblyPath, ignored);
#endif
}

} // namespace optiq::cpp
