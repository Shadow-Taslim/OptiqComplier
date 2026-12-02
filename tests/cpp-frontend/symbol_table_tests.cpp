#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

#include "optiq/cpp/parser.hpp"
#include "optiq/cpp/semantic.hpp"

namespace {

struct TestCase {
    const char* name;
    const char* source;
    const char* expected;
};

const std::vector<TestCase>& tests() {
    static const std::vector<TestCase> all = {
        {"global_declarations", "int globalValue = 10; int main() { return 0; }", "Global variable in scope 0"},
        {"function_scope", "int main() { int x = 20; return x; }", "Local x in Function:main"},
        {"nested_block_scope", "int main() { { int y = 30; } return 0; }", "Block scope linked to function"},
        {"scope_entry_exit", "global -> function -> block -> function -> global", "Balanced scope stack"},
        {"variable_lookup", "declare global x; enter block; lookup x", "Current scope misses; full lookup finds"},
        {"parent_scope_lookup", "function x; nested block lookup x", "Parent function declaration found"},
        {"same_scope_redeclaration", "int main() { int x; int x; return 0; }", "SEM002 diagnostic"},
        {"legal_nested_shadowing", "int main() { int x; { int x; } return 0; }", "Two x symbols in distinct scopes"},
        {"function_registration", "int add(int a, int b) { return a + b; }", "Function signature registered"},
        {"parameter_registration", "int add(int a, int b) { return a + b; }", "Parameters in function scope"},
    };
    return all;
}

const optiq::cpp::Symbol* find(const optiq::cpp::SymbolTable& table,
                               const std::string& name) {
    const auto& symbols = table.symbols();
    const auto found = std::find_if(symbols.begin(), symbols.end(), [&](const auto& symbol) {
        return symbol.name == name;
    });
    return found == symbols.end() ? nullptr : &*found;
}

bool hasCode(const optiq::cpp::SemanticAnalyzer& analyzer, const std::string& code) {
    return std::any_of(analyzer.diagnostics().begin(), analyzer.diagnostics().end(),
        [&](const auto& diagnostic) { return diagnostic.code == code; });
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    const auto& all = tests();
    const auto test = std::find_if(all.begin(), all.end(), [&](const auto& candidate) {
        return candidate.name == std::string(argv[1]);
    });
    if (test == all.end()) return 1;
    std::cout << "Test: " << test->name << "\nInput: " << test->source
              << "\nExpected: " << test->expected << '\n';

    bool passed = false;
    std::string actual;
    const std::string name = test->name;
    if (name == "scope_entry_exit" || name == "variable_lookup" || name == "parent_scope_lookup") {
        optiq::cpp::SymbolTable table;
        optiq::cpp::Symbol symbol;
        symbol.name = "x";
        symbol.type = optiq::cpp::Type::intType();
        table.declare(symbol);
        auto& function = table.enterFunctionScope("main");
        auto& block = table.enterBlockScope();
        const bool parent = block.parent == &function && table.lookup("x") != nullptr &&
                            table.lookupCurrent("x") == nullptr;
        table.leaveScope();
        const bool backInFunction = table.currentScope().kind == optiq::cpp::ScopeKind::Function;
        table.leaveScope();
        const bool backInGlobal = table.currentScope().kind == optiq::cpp::ScopeKind::Global;
        passed = parent && backInFunction && backInGlobal;
        actual = "parent lookup=" + std::string(parent ? "valid" : "invalid") +
                 "; scope exits=" + (backInFunction && backInGlobal ? "balanced" : "invalid");
    } else {
        const auto parsed = optiq::cpp::parse(test->source, "symbols.cpp");
        if (!parsed.success()) {
            std::cout << "Actual: parser failed\nFAIL\n";
            return 1;
        }
        optiq::cpp::SemanticAnalyzer analyzer;
        const bool valid = analyzer.analyze(*parsed.program, "symbols.cpp");
        const auto& table = analyzer.symbolTable();
        if (name == "global_declarations") {
            const auto* x = find(table, "globalValue");
            passed = valid && x && x->scopeId == 0 && table.lookupCurrent("globalValue");
            actual = "globalValue scope=" + (x ? std::to_string(x->scopeId) : "missing");
        } else if (name == "function_scope") {
            const auto* x = find(table, "x");
            passed = valid && x && table.scopes()[x->scopeId]->displayName() == "Function:main";
            actual = x ? table.scopes()[x->scopeId]->displayName() : "missing";
        } else if (name == "nested_block_scope") {
            const auto* y = find(table, "y");
            passed = valid && y && table.scopes()[y->scopeId]->kind == optiq::cpp::ScopeKind::Block &&
                     table.scopes()[y->scopeId]->parent->kind == optiq::cpp::ScopeKind::Function;
            actual = y ? table.scopes()[y->scopeId]->displayName() : "missing";
        } else if (name == "same_scope_redeclaration") {
            passed = !valid && hasCode(analyzer, "SEM002");
            actual = valid ? "accepted" : "SEM002 emitted";
        } else if (name == "legal_nested_shadowing") {
            const auto count = std::count_if(table.symbols().begin(), table.symbols().end(),
                [](const auto& symbol) { return symbol.name == "x"; });
            passed = valid && count == 2 && table.symbols().size() >= 3;
            actual = "x declarations=" + std::to_string(count) + "; semantic success=" +
                     (valid ? "true" : "false");
        } else if (name == "function_registration") {
            const auto* f = find(table, "add");
            passed = valid && f && f->category == optiq::cpp::SymbolCategory::Function &&
                     f->isDefined && f->parameterTypes.size() == 2;
            actual = f ? "add int(int, int), defined=true" : "missing";
        } else if (name == "parameter_registration") {
            const auto* a = find(table, "a");
            passed = valid && a && a->category == optiq::cpp::SymbolCategory::Parameter &&
                     a->isParameter && table.scopes()[a->scopeId]->displayName() == "Function:add";
            actual = a ? "a is Parameter in Function:add" : "missing";
        }
    }
    std::cout << "Actual: " << actual << '\n' << (passed ? "PASS\n" : "FAIL\n");
    return passed ? 0 : 1;
}
