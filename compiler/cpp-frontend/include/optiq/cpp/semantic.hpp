#pragma once

#include <memory>
#include <string>
#include <vector>

#include "optiq/cpp/ast.hpp"
#include "optiq/cpp/diagnostics.hpp"
#include "optiq/cpp/symbol_table.hpp"

namespace optiq::cpp {

class SemanticAnalyzer {
public:
    SemanticAnalyzer();
    ~SemanticAnalyzer();
    SemanticAnalyzer(SemanticAnalyzer&&) noexcept;
    SemanticAnalyzer& operator=(SemanticAnalyzer&&) noexcept;
    SemanticAnalyzer(const SemanticAnalyzer&) = delete;
    SemanticAnalyzer& operator=(const SemanticAnalyzer&) = delete;

    // Runs as a distinct phase after parsing. Returns false when any error is emitted.
    bool analyze(const ProgramNode& program, const std::string& sourceName = {});
    const SymbolTable& symbolTable() const;
    const std::vector<Diagnostic>& diagnostics() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace optiq::cpp
