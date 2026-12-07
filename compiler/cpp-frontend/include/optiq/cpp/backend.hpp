#pragma once

#include <string>

#include "optiq/cpp/tac.hpp"

namespace optiq::cpp {

struct BackendOptions {
    // MinGW-w64 x86-64 GNU assembler syntax, emitted as a COFF-compatible .s file.
    std::string sourceName = "<input>";
};

// Lowers structured TAC to x86-64 Windows assembly using the MinGW-w64/GNU ABI.
// Throws std::runtime_error for malformed or unsupported TAC rather than
// emitting code with guessed semantics.
std::string emitWindowsX64Assembly(const TacProgram& program,
                                  const BackendOptions& options = {});

} // namespace optiq::cpp
