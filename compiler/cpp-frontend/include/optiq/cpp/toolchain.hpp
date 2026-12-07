#pragma once

#include <filesystem>
#include <string>

#include "optiq/cpp/tac.hpp"

namespace optiq::cpp {

// Writes GNU assembler source to the requested output path.
void writeAssemblyFile(const TacProgram& program, const std::filesystem::path& output,
                       const std::string& sourceName = {});

// Uses the MinGW-w64 g++ driver to assemble and link a Windows executable.
// On failure, the generated assembly is retained next to the output executable.
void buildWindowsExecutable(const TacProgram& program,
                            const std::filesystem::path& output,
                            const std::string& driver = "g++",
                            const std::string& sourceName = {});

} // namespace optiq::cpp
