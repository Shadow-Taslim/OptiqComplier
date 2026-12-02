#pragma once

#include <cstddef>
#include <string>
#include <utility>

namespace optiq::cpp {

enum class DiagnosticSeverity { Warning, Error };

struct RelatedDiagnosticLocation {
    std::string filename;
    std::size_t line = 1;
    std::size_t column = 1;
    std::string message;
};

struct Diagnostic {
    Diagnostic(std::string message = {}, std::size_t line = 1, std::size_t column = 1)
        : message(std::move(message)), line(line), column(column) {}

    std::string message;
    std::size_t line = 1;
    std::size_t column = 1;
    std::string code;
    std::string filename;
    DiagnosticSeverity severity = DiagnosticSeverity::Error;
    RelatedDiagnosticLocation related;
};

} // namespace optiq::cpp
