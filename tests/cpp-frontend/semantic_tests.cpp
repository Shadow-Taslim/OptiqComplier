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
    bool valid;
    const char* code;
};

const std::vector<TestCase>& tests() {
    static const std::vector<TestCase> all = {
        {"valid_declaration", "int main() { int x = 1; float y = 2; return 0; }", "Declarations accepted", true, ""},
        {"undeclared_variable", "int main() { x = 10; return 0; }", "SEM001 undeclared identifier", false, "SEM001"},
        {"duplicate_declaration", "int main() { int x = 1; int x = 2; return 0; }", "SEM002 same-scope redeclaration", false, "SEM002"},
        {"valid_assignment", "int main() { char c = 'a'; int x; x = c; return 0; }", "char widens to int", true, ""},
        {"invalid_assignment", "int main() { int x; x = \"hello\"; return 0; }", "SEM003 string-to-int rejection", false, "SEM003"},
        {"valid_arithmetic", "int main() { double r = 10 + 20.5; return 0; }", "Numeric promotion to double", true, ""},
        {"invalid_arithmetic", "int main() { bool r = true + false; return 0; }", "SEM005 boolean arithmetic rejection", false, "SEM005"},
        {"valid_logical", "int main() { bool r = 1 && true || 0; return 0; }", "Scalar logical operands accepted", true, ""},
        {"invalid_logical", "int main() { bool r = \"bad\" && true; return 0; }", "SEM005 string logical operand", false, "SEM005"},
        {"valid_relational", "int main() { bool r = 1 < 2.0; return 0; }", "Numeric comparison returns bool", true, ""},
        {"valid_numeric_conversion", "int main() { char c = 'a'; int i = c; float f = i; double d = f; return 0; }", "Documented widening conversions", true, ""},
        {"invalid_numeric_conversion", "int main() { int i = 1.5; return 0; }", "SEM003 double-to-int narrowing", false, "SEM003"},
        {"valid_function_call", "int add(int a, int b) { return a + b; } int main() { return add(1, 2); }", "Function call accepted", true, ""},
        {"incorrect_argument_count", "int add(int a, int b) { return a + b; } int main() { return add(1); }", "SEM009 argument count", false, "SEM009"},
        {"incorrect_argument_type", "int twice(int a) { return a * 2; } int main() { return twice(1.5); }", "SEM010 argument type", false, "SEM010"},
        {"valid_return", "int value() { return 'a'; } int main() { return value(); }", "char return widens to int", true, ""},
        {"invalid_return_type", "int value() { return 1.5; } int main() { return 0; }", "SEM011 narrowing return", false, "SEM011"},
        {"invalid_condition_type", "int main() { if (\"bad\") { return 1; } return 0; }", "SEM006 non-scalar condition", false, "SEM006"},
        {"valid_nested_scope", "int main() { int x = 1; { int x = 2; x += 1; } return x; }", "Legal nested shadowing", true, ""},
        {"invalid_nested_scope_access", "int main() { { int y = 2; } return y; }", "SEM001 after scope exit", false, "SEM001"},
        {"forward_function_call", "int main() { return later(2); } int later(int x) { return x; }", "Later definition pre-registered", true, ""},
        {"duplicate_function_definition", "int f() { return 1; } int f() { return 2; } int main() { return 0; }", "SEM008 duplicate definition", false, "SEM008"},
        {"valid_break_continue", "int main() { while (true) { break; } for (;;) { continue; } return 0; }", "Loop control accepted", true, ""},
        {"invalid_break_continue", "int main() { break; continue; return 0; }", "SEM013 loop-control diagnostics", false, "SEM013"},
        {"void_return_value", "void f() { return 1; } int main() { return 0; }", "SEM011 value from void function", false, "SEM011"},
        {"nonvoid_missing_return", "int f() { return; } int main() { return 0; }", "SEM011 missing return value", false, "SEM011"},
    };
    return all;
}

std::string escaped(const std::string& input) {
    std::string result;
    for (char ch : input) {
        if (ch == '\n') result += "\\n";
        else result += ch;
    }
    return result;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: optiq_cpp_semantic_tests <test-name>\n";
        return 1;
    }
    const auto& all = tests();
    const auto test = std::find_if(all.begin(), all.end(), [&](const auto& candidate) {
        return candidate.name == std::string(argv[1]);
    });
    if (test == all.end()) {
        std::cerr << "Unknown test: " << argv[1] << '\n';
        return 1;
    }

    std::cout << "Test: " << test->name << "\nInput: " << escaped(test->source)
              << "\nExpected: " << test->expected << '\n';
    const std::string filename = std::string(test->name) + ".cpp";
    const auto parsed = optiq::cpp::parse(test->source, filename);
    if (!parsed.success()) {
        std::cout << "Actual: parser rejected semantic fixture\nFAIL\n";
        return 1;
    }

    optiq::cpp::SemanticAnalyzer analyzer;
    const bool valid = analyzer.analyze(*parsed.program, filename);
    std::string actualCodes;
    bool locationsValid = true;
    for (const auto& diagnostic : analyzer.diagnostics()) {
        if (!actualCodes.empty()) actualCodes += ',';
        actualCodes += diagnostic.code;
        locationsValid = locationsValid && diagnostic.line >= 1 && diagnostic.column >= 1 &&
                         diagnostic.filename == filename;
    }
    const bool hasExpectedCode = std::string(test->code).empty() ||
        analyzer.diagnostics().end() != std::find_if(analyzer.diagnostics().begin(),
            analyzer.diagnostics().end(), [&](const auto& diagnostic) {
                return diagnostic.code == test->code;
            });
    const bool passed = valid == test->valid && hasExpectedCode && locationsValid;
    std::cout << "Actual: semantic " << (valid ? "SUCCESS" : "FAILED")
              << "; codes=" << (actualCodes.empty() ? "none" : actualCodes)
              << "; source locations=" << (locationsValid ? "valid" : "invalid") << '\n'
              << (passed ? "PASS\n" : "FAIL\n");
    return passed ? 0 : 1;
}
