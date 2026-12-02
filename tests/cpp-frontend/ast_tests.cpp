#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

#include "optiq/cpp/ast_printer.hpp"
#include "optiq/cpp/parser.hpp"

namespace {

using namespace optiq::cpp;

struct Collector : ASTVisitor {
    std::vector<NodeKind> kinds;
    bool locationsValid = true;

    void collect(const Node& node) {
        kinds.push_back(node.kind);
        locationsValid = locationsValid && node.location.line >= 1 && node.location.column >= 1 &&
                         node.location.endLine >= node.location.line &&
                         node.location.filename == "ast-test.cpp";
    }
    void child(const NodePtr& node) { if (node) node->accept(*this); }
    void list(const NodeList& nodes) { for (const auto& node : nodes) child(node); }

    void visit(const ProgramNode& n) override { collect(n); list(n.declarations); }
    void visit(const FunctionDeclarationNode& n) override { collect(n); list(n.parameters); }
    void visit(const FunctionDefinitionNode& n) override {
        collect(n); list(n.parameters); child(n.body);
    }
    void visit(const ParameterNode& n) override { collect(n); }
    void visit(const VariableDeclarationNode& n) override { collect(n); child(n.initializer); }
    void visit(const BlockStatementNode& n) override { collect(n); list(n.statements); }
    void visit(const ExpressionStatementNode& n) override { collect(n); child(n.expression); }
    void visit(const EmptyStatementNode& n) override { collect(n); }
    void visit(const ErrorStatementNode& n) override { collect(n); }
    void visit(const IfStatementNode& n) override {
        collect(n); child(n.condition); child(n.thenBranch); child(n.elseBranch);
    }
    void visit(const WhileStatementNode& n) override {
        collect(n); child(n.condition); child(n.body);
    }
    void visit(const ForStatementNode& n) override {
        collect(n); child(n.initialization); child(n.condition); child(n.update); child(n.body);
    }
    void visit(const DoWhileStatementNode& n) override {
        collect(n); child(n.body); child(n.condition);
    }
    void visit(const ReturnStatementNode& n) override { collect(n); child(n.expression); }
    void visit(const BreakStatementNode& n) override { collect(n); }
    void visit(const ContinueStatementNode& n) override { collect(n); }
    void visit(const AssignmentExpressionNode& n) override {
        collect(n); child(n.target); child(n.value);
    }
    void visit(const BinaryExpressionNode& n) override {
        collect(n); child(n.left); child(n.right);
    }
    void visit(const UnaryExpressionNode& n) override { collect(n); child(n.operand); }
    void visit(const FunctionCallNode& n) override { collect(n); child(n.callee); list(n.arguments); }
    void visit(const IdentifierNode& n) override { collect(n); }
    void visit(const LiteralNode& n) override { collect(n); }
    void visit(const StreamOutputNode& n) override { collect(n); list(n.values); }
    void visit(const StreamInputNode& n) override { collect(n); list(n.targets); }
    void visit(const PreprocessorNode& n) override { collect(n); }
    void visit(const UsingNamespaceNode& n) override { collect(n); }
};

struct TestCase {
    const char* name;
    const char* source;
    const char* expected;
    NodeKind kind;
};

const std::vector<TestCase>& tests() {
    static const std::vector<TestCase> all = {
        {"simple_program", "int main() { return 0; }", "Program and main function nodes", NodeKind::Program},
        {"variable_declaration", "int main() { int total = 0; return total; }", "Typed variable declaration with initializer", NodeKind::VariableDeclaration},
        {"function", "int add(int a, int b) { return a + b; }", "Function definition and parameters", NodeKind::FunctionDefinition},
        {"binary_expression", "int main() { int x = 2 + 3 * 4; return x; }", "Binary expression nodes", NodeKind::BinaryExpression},
        {"unary_expression", "int main() { bool x = !false; return 0; }", "Unary expression node", NodeKind::UnaryExpression},
        {"if_statement", "int main() { if (true) return 0; else return 1; }", "If statement with branches", NodeKind::IfStatement},
        {"while_loop", "int main() { while (false) { break; } return 0; }", "While and break nodes", NodeKind::BreakStatement},
        {"for_loop", "int main() { for (int i = 0; i < 2; i++) { continue; } return 0; }", "For and continue nodes", NodeKind::ContinueStatement},
        {"function_call", "int f(int x) { return x; } int main() { return f(1); }", "Function call with argument", NodeKind::FunctionCall},
        {"return_statement", "int main() { return 42; }", "Return and literal nodes", NodeKind::ReturnStatement},
        {"nested_block", "int main() { { int x = 1; } return 0; }", "Nested block statement", NodeKind::BlockStatement},
        {"stream_operation", "int main() { int x; std::cin >> x; std::cout << x << std::endl; return 0; }", "Stream input/output nodes", NodeKind::StreamOutput},
    };
    return all;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: optiq_cpp_ast_tests <test-name>\n";
        return 1;
    }
    const auto& all = tests();
    const auto test = std::find_if(all.begin(), all.end(), [&](const auto& candidate) {
        return candidate.name == std::string(argv[1]);
    });
    if (test == all.end()) return 1;

    std::cout << "Test: " << test->name << "\nInput: " << test->source
              << "\nExpected: " << test->expected << '\n';
    const auto parsed = optiq::cpp::parse(test->source, "ast-test.cpp");
    if (!parsed.success()) {
        std::cout << "Actual: parser failed\nFAIL\n";
        return 1;
    }
    Collector collector;
    parsed.program->accept(collector);
    const bool found = std::find(collector.kinds.begin(), collector.kinds.end(), test->kind) !=
                       collector.kinds.end();
    std::cout << "Actual: visitor traversed " << collector.kinds.size()
              << " structural nodes; target=" << (found ? "found" : "missing")
              << "; ranges=" << (collector.locationsValid ? "valid" : "invalid") << '\n'
              << (found && collector.locationsValid ? "PASS\n" : "FAIL\n");
    return found && collector.locationsValid ? 0 : 1;
}
