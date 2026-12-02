#include "optiq/cpp/semantic.hpp"

#include <algorithm>
#include <unordered_map>
#include <utility>

namespace optiq::cpp {

struct SemanticAnalyzer::Impl : ASTVisitor {
    SymbolTable symbols;
    std::vector<Diagnostic> diagnostics;
    std::unordered_map<const Node*, Type> expressionTypes;
    std::string sourceName;
    const FunctionDefinitionNode* currentFunction = nullptr;
    Type currentReturnType = Type::errorType();
    int loopDepth = 0;

    bool analyze(const ProgramNode& program, const std::string& filename) {
        symbols.reset();
        diagnostics.clear();
        expressionTypes.clear();
        sourceName = filename.empty() ? program.location.filename : filename;
        currentFunction = nullptr;
        currentReturnType = Type::errorType();
        loopDepth = 0;
        program.accept(*this);
        return std::none_of(diagnostics.begin(), diagnostics.end(), [](const Diagnostic& item) {
            return item.severity == DiagnosticSeverity::Error;
        });
    }

    void error(const SourceLocation& location, const std::string& code,
               const std::string& message, const Symbol* related = nullptr) {
        Diagnostic diagnostic;
        diagnostic.message = message;
        diagnostic.line = location.line;
        diagnostic.column = location.column;
        diagnostic.code = code;
        diagnostic.filename = location.filename.empty() ? sourceName : location.filename;
        diagnostic.severity = DiagnosticSeverity::Error;
        if (related) {
            diagnostic.related.filename = related->declarationLocation.filename.empty()
                ? sourceName : related->declarationLocation.filename;
            diagnostic.related.line = related->declarationLocation.line;
            diagnostic.related.column = related->declarationLocation.column;
            diagnostic.related.message = "previous declaration of '" + related->name + "'";
        }
        diagnostics.push_back(std::move(diagnostic));
    }

    Type typeOf(const Node* node) const {
        if (!node) return Type::errorType();
        const auto found = expressionTypes.find(node);
        return found == expressionTypes.end() ? Type::errorType() : found->second;
    }

    Type record(const Node& node, Type type) {
        expressionTypes[&node] = type;
        return type;
    }

    Type visitExpression(const NodePtr& expression) {
        if (!expression) return Type::errorType();
        expression->accept(*this);
        return typeOf(expression.get());
    }

    static bool isVariable(const Symbol* symbol) {
        return symbol && (symbol->category == SymbolCategory::Variable ||
                          symbol->category == SymbolCategory::Parameter);
    }

    Symbol* assignableIdentifier(const IdentifierNode& identifier) {
        Symbol* symbol = symbols.lookup(identifier.name);
        if (!symbol) {
            error(identifier.location, "SEM001",
                  "use of undeclared identifier '" + identifier.name + "'");
            return nullptr;
        }
        if (!isVariable(symbol)) {
            error(identifier.location, "SEM017",
                  "assignment target '" + identifier.name + "' is not a modifiable variable",
                  symbol);
            return nullptr;
        }
        return symbol;
    }

    void checkCondition(const NodePtr& condition) {
        if (!condition) return;
        const Type type = visitExpression(condition);
        if (!type.isError() && !type.isScalar()) {
            error(condition->location, "SEM006",
                  "condition requires a scalar value, but received " + typeName(type));
        }
    }

    void registerGlobalVariable(const VariableDeclarationNode& node) {
        const Type type = typeFromName(node.typeName);
        if (type.isError() || type.isVoid()) {
            error(node.location, "SEM004",
                  "invalid variable declaration type '" + node.typeName + "'");
        }
        Symbol symbol;
        symbol.name = node.name;
        symbol.category = SymbolCategory::Variable;
        symbol.type = type;
        symbol.declarationLocation = node.location;
        const auto result = symbols.declare(std::move(symbol));
        if (!result.inserted) {
            error(node.location, "SEM002", "redeclaration of '" + node.name + "'", result.existing);
        }
    }

    void registerFunction(const FunctionDeclarationNode& node, bool isDefinition) {
        std::vector<Type> parameterTypes;
        for (const auto& parameter : node.parameters) {
            const auto& value = static_cast<const ParameterNode&>(*parameter);
            const Type type = typeFromName(value.typeName);
            if (type.isError() || type.isVoid()) {
                error(value.location, "SEM004",
                      "invalid parameter type '" + value.typeName + "'");
            }
            parameterTypes.push_back(type);
        }
        const Type returnType = typeFromName(node.returnType);
        if (returnType.isError()) {
            error(node.location, "SEM004", "invalid function return type '" + node.returnType + "'");
        }

        Symbol candidate;
        candidate.name = node.name;
        candidate.category = SymbolCategory::Function;
        candidate.type = returnType;
        candidate.returnType = returnType;
        candidate.parameterTypes = parameterTypes;
        candidate.declarationLocation = node.location;
        candidate.isDefined = isDefinition;

        const auto result = symbols.declare(std::move(candidate));
        if (result.inserted) return;
        Symbol* existing = result.existing;
        if (existing->category != SymbolCategory::Function) {
            error(node.location, "SEM002",
                  "function '" + node.name + "' conflicts with an existing declaration", existing);
            return;
        }
        if (existing->returnType != returnType || existing->parameterTypes != parameterTypes) {
            error(node.location, "SEM007",
                  "conflicting declaration of function '" + node.name + "'", existing);
            return;
        }
        if (isDefinition && existing->isDefined) {
            error(node.location, "SEM008",
                  "duplicate definition of function '" + node.name + "'", existing);
            return;
        }
        if (isDefinition) existing->isDefined = true;
    }

    void visit(const ProgramNode& node) override {
        // Register all global declarations first so function order does not affect calls.
        for (const auto& declaration : node.declarations) {
            if (!declaration) continue;
            if (declaration->kind == NodeKind::VariableDeclaration) {
                registerGlobalVariable(static_cast<const VariableDeclarationNode&>(*declaration));
            } else if (declaration->kind == NodeKind::FunctionDeclaration ||
                       declaration->kind == NodeKind::FunctionDefinition) {
                const auto& function = static_cast<const FunctionDeclarationNode&>(*declaration);
                registerFunction(function, declaration->kind == NodeKind::FunctionDefinition);
            }
        }
        for (const auto& declaration : node.declarations) {
            if (!declaration) continue;
            if (declaration->kind == NodeKind::VariableDeclaration ||
                declaration->kind == NodeKind::FunctionDefinition) {
                declaration->accept(*this);
            }
        }
    }

    void visit(const FunctionDeclarationNode&) override {}

    void visit(const FunctionDefinitionNode& node) override {
        const auto* previousFunction = currentFunction;
        const Type previousReturn = currentReturnType;
        currentFunction = &node;
        currentReturnType = typeFromName(node.returnType);
        symbols.enterFunctionScope(node.name);

        for (const auto& parameter : node.parameters) {
            const auto& value = static_cast<const ParameterNode&>(*parameter);
            Symbol symbol;
            symbol.name = value.name;
            symbol.category = SymbolCategory::Parameter;
            symbol.type = typeFromName(value.typeName);
            symbol.isParameter = true;
            symbol.declarationLocation = value.location;
            const auto result = symbols.declare(std::move(symbol));
            if (!result.inserted) {
                error(value.location, "SEM002",
                      "redeclaration of parameter '" + value.name + "'", result.existing);
            }
        }

        if (node.body) {
            if (node.body->kind == NodeKind::BlockStatement) {
                const auto& body = static_cast<const BlockStatementNode&>(*node.body);
                for (const auto& statement : body.statements) {
                    if (statement) statement->accept(*this);
                }
            } else {
                node.body->accept(*this);
            }
        }
        symbols.leaveScope();
        currentFunction = previousFunction;
        currentReturnType = previousReturn;
    }

    void visit(const ParameterNode& node) override {
        Symbol symbol;
        symbol.name = node.name;
        symbol.category = SymbolCategory::Parameter;
        symbol.type = typeFromName(node.typeName);
        symbol.isParameter = true;
        symbol.declarationLocation = node.location;
        const auto result = symbols.declare(std::move(symbol));
        if (!result.inserted) {
            error(node.location, "SEM002", "redeclaration of parameter '" + node.name + "'",
                  result.existing);
        }
    }

    void visit(const VariableDeclarationNode& node) override {
        const Type destination = typeFromName(node.typeName);
        if (destination.isError() || destination.isVoid()) {
            error(node.location, "SEM004",
                  "invalid variable declaration type '" + node.typeName + "'");
        }

        // Globals were pre-registered; locals and for-loop declarations enter here.
        if (symbols.currentScope().kind != ScopeKind::Global) {
            Symbol symbol;
            symbol.name = node.name;
            symbol.category = SymbolCategory::Variable;
            symbol.type = destination;
            symbol.declarationLocation = node.location;
            const auto result = symbols.declare(std::move(symbol));
            if (!result.inserted) {
                error(node.location, "SEM002", "redeclaration of '" + node.name + "'",
                      result.existing);
            }
        }

        if (node.initializer) {
            const Type source = visitExpression(node.initializer);
            if (!destination.isError() && !destination.isVoid() && !source.isError() &&
                !canAssign(destination, source)) {
                error(node.location, "SEM003",
                      "incompatible initializer: cannot assign " + typeName(source) + " to " +
                      typeName(destination));
            }
        }
    }

    void visit(const BlockStatementNode& node) override {
        symbols.enterBlockScope();
        for (const auto& statement : node.statements) {
            if (statement) statement->accept(*this);
        }
        symbols.leaveScope();
    }

    void visit(const ExpressionStatementNode& node) override {
        if (node.expression) visitExpression(node.expression);
    }
    void visit(const EmptyStatementNode&) override {}
    void visit(const ErrorStatementNode&) override {}

    void visit(const IfStatementNode& node) override {
        checkCondition(node.condition);
        if (node.thenBranch) node.thenBranch->accept(*this);
        if (node.elseBranch) node.elseBranch->accept(*this);
    }

    void visit(const WhileStatementNode& node) override {
        checkCondition(node.condition);
        ++loopDepth;
        if (node.body) node.body->accept(*this);
        --loopDepth;
    }

    void visit(const ForStatementNode& node) override {
        symbols.enterBlockScope();
        if (node.initialization) node.initialization->accept(*this);
        checkCondition(node.condition);
        if (node.update) visitExpression(node.update);
        ++loopDepth;
        if (node.body) node.body->accept(*this);
        --loopDepth;
        symbols.leaveScope();
    }

    void visit(const DoWhileStatementNode& node) override {
        ++loopDepth;
        if (node.body) node.body->accept(*this);
        --loopDepth;
        checkCondition(node.condition);
    }

    void visit(const ReturnStatementNode& node) override {
        if (!currentFunction) {
            error(node.location, "SEM012", "return statement outside a function");
            if (node.expression) visitExpression(node.expression);
            return;
        }
        if (currentReturnType.isVoid()) {
            if (node.expression) {
                const Type value = visitExpression(node.expression);
                if (!value.isError()) {
                    error(node.location, "SEM011", "void function cannot return a value");
                }
            }
            return;
        }
        if (!node.expression) {
            error(node.location, "SEM011",
                  "non-void function must return a value of type " + typeName(currentReturnType));
            return;
        }
        const Type value = visitExpression(node.expression);
        if (!value.isError() && !canAssign(currentReturnType, value)) {
            error(node.location, "SEM011",
                  "incompatible return type: cannot return " + typeName(value) + " from " +
                  typeName(currentReturnType) + " function");
        }
    }

    void visit(const BreakStatementNode& node) override {
        if (loopDepth == 0) error(node.location, "SEM013", "break statement outside a loop");
    }

    void visit(const ContinueStatementNode& node) override {
        if (loopDepth == 0) error(node.location, "SEM013", "continue statement outside a loop");
    }

    void visit(const AssignmentExpressionNode& node) override {
        const Type value = visitExpression(node.value);
        const auto* target = dynamic_cast<const IdentifierNode*>(node.target.get());
        if (!target) {
            error(node.location, "SEM017", "assignment target is not a modifiable variable");
            if (node.target) node.target->accept(*this);
            record(node, Type::errorType());
            return;
        }
        Symbol* symbol = assignableIdentifier(*target);
        if (!symbol) {
            record(node, Type::errorType());
            return;
        }
        const Type destination = symbol->type;
        if (!value.isError()) {
            if (node.operation == "=") {
                if (!canAssign(destination, value)) {
                    error(node.location, "SEM003",
                          "incompatible assignment: cannot assign " + typeName(value) + " to " +
                          typeName(destination));
                }
            } else {
                const std::string arithmetic = node.operation.substr(0, 1);
                if (!destination.isNumeric() || !value.isNumeric()) {
                    error(node.location, "SEM005",
                          "compound assignment '" + node.operation + "' requires numeric operands");
                } else {
                    const Type result = numericPromotion(destination, value);
                    if (!canAssign(destination, result)) {
                        error(node.location, "SEM003",
                              "compound assignment '" + node.operation +
                              "' would narrow " + typeName(result) + " to " + typeName(destination));
                    }
                }
            }
        }
        record(node, destination);
    }

    void visit(const BinaryExpressionNode& node) override {
        const Type left = visitExpression(node.left);
        const Type right = visitExpression(node.right);
        if (left.isError() || right.isError()) {
            record(node, Type::errorType());
            return;
        }
        const std::string& op = node.operation;
        if (op == "+" || op == "-" || op == "*" || op == "/" || op == "%") {
            if (!left.isNumeric() || !right.isNumeric()) {
                error(node.location, "SEM005",
                      "operator '" + op + "' requires numeric operands, received " +
                      typeName(left) + " and " + typeName(right));
                record(node, Type::errorType());
            } else if (op == "%" && (!left.isIntegral() || !right.isIntegral())) {
                error(node.location, "SEM005", "operator '%' requires integral operands");
                record(node, Type::errorType());
            } else {
                record(node, numericPromotion(left, right));
            }
            return;
        }
        if (op == "<" || op == ">" || op == "<=" || op == ">=") {
            if (!left.isNumeric() || !right.isNumeric()) {
                error(node.location, "SEM005",
                      "relational operator '" + op + "' requires numeric operands");
                record(node, Type::errorType());
            } else {
                record(node, Type::boolType());
            }
            return;
        }
        if (op == "==" || op == "!=") {
            const bool compatible = (left.isNumeric() && right.isNumeric()) ||
                                    (left == Type::boolType() && right == Type::boolType());
            if (!compatible) {
                error(node.location, "SEM005",
                      "equality operator '" + op + "' received incompatible operands " +
                      typeName(left) + " and " + typeName(right));
                record(node, Type::errorType());
            } else {
                record(node, Type::boolType());
            }
            return;
        }
        if (op == "&&" || op == "||") {
            if (!left.isScalar() || !right.isScalar()) {
                error(node.location, "SEM005",
                      "logical operator '" + op + "' requires scalar operands");
                record(node, Type::errorType());
            } else {
                record(node, Type::boolType());
            }
            return;
        }
        if (op == "&" || op == "|" || op == "^") {
            if (!left.isIntegral() || !right.isIntegral()) {
                error(node.location, "SEM005",
                      "bitwise operator '" + op + "' requires int or char operands");
                record(node, Type::errorType());
            } else {
                record(node, Type::intType());
            }
            return;
        }
        error(node.location, "SEM005", "unsupported binary operator '" + op + "'");
        record(node, Type::errorType());
    }

    void visit(const UnaryExpressionNode& node) override {
        const Type operand = visitExpression(node.operand);
        if (operand.isError()) {
            record(node, Type::errorType());
            return;
        }
        const std::string& op = node.operation;
        if (op == "++" || op == "--") {
            const auto* identifier = dynamic_cast<const IdentifierNode*>(node.operand.get());
            if (!identifier || !isVariable(symbols.lookup(identifier->name))) {
                error(node.location, "SEM017",
                      "operator '" + op + "' requires a modifiable variable");
                record(node, Type::errorType());
            } else if (!operand.isNumeric()) {
                error(node.location, "SEM005",
                      "operator '" + op + "' requires a numeric variable");
                record(node, Type::errorType());
            } else {
                record(node, operand);
            }
            return;
        }
        if (op == "+" || op == "-") {
            if (!operand.isNumeric()) {
                error(node.location, "SEM005",
                      "unary operator '" + op + "' requires a numeric operand");
                record(node, Type::errorType());
            } else {
                record(node, operand == Type::charType() ? Type::intType() : operand);
            }
            return;
        }
        if (op == "!") {
            if (!operand.isScalar()) {
                error(node.location, "SEM005", "operator '!' requires a scalar operand");
                record(node, Type::errorType());
            } else {
                record(node, Type::boolType());
            }
            return;
        }
        if (op == "~") {
            if (!operand.isIntegral()) {
                error(node.location, "SEM005", "operator '~' requires an int or char operand");
                record(node, Type::errorType());
            } else {
                record(node, Type::intType());
            }
            return;
        }
        error(node.location, "SEM005", "unsupported unary operator '" + op + "'");
        record(node, Type::errorType());
    }

    void visit(const FunctionCallNode& node) override {
        std::vector<Type> arguments;
        arguments.reserve(node.arguments.size());
        for (const auto& argument : node.arguments) {
            arguments.push_back(visitExpression(argument));
        }

        const auto* callee = dynamic_cast<const IdentifierNode*>(node.callee.get());
        if (!callee) {
            if (node.callee) node.callee->accept(*this);
            error(node.location, "SEM016", "called expression is not a supported function name");
            record(node, Type::errorType());
            return;
        }
        const Symbol* function = symbols.lookup(callee->name);
        if (!function) {
            error(callee->location, "SEM015",
                  "call to undeclared function '" + callee->name + "'");
            record(node, Type::errorType());
            return;
        }
        if (function->category != SymbolCategory::Function) {
            error(callee->location, "SEM016",
                  "'" + callee->name + "' is not a function", function);
            record(node, Type::errorType());
            return;
        }
        if (arguments.size() != function->parameterTypes.size()) {
            error(node.location, "SEM009",
                  "function '" + callee->name + "' expects " +
                  std::to_string(function->parameterTypes.size()) + " argument(s), received " +
                  std::to_string(arguments.size()), function);
        } else {
            for (std::size_t i = 0; i < arguments.size(); ++i) {
                if (!arguments[i].isError() &&
                    !canAssign(function->parameterTypes[i], arguments[i])) {
                    error(node.arguments[i]->location, "SEM010",
                          "argument " + std::to_string(i + 1) + " of '" + callee->name +
                          "' expects " + typeName(function->parameterTypes[i]) + ", received " +
                          typeName(arguments[i]), function);
                }
            }
        }
        record(node, function->returnType);
    }

    void visit(const IdentifierNode& node) override {
        const Symbol* symbol = symbols.lookup(node.name);
        if (!symbol) {
            error(node.location, "SEM001", "use of undeclared identifier '" + node.name + "'");
            record(node, Type::errorType());
            return;
        }
        if (!isVariable(symbol)) {
            error(node.location, "SEM016",
                  "function '" + node.name + "' cannot be used as a value", symbol);
            record(node, Type::errorType());
            return;
        }
        record(node, symbol->type);
    }

    void visit(const LiteralNode& node) override {
        switch (node.literalKind) {
        case LiteralKind::Integer: record(node, Type::intType()); break;
        case LiteralKind::Floating:
            record(node, !node.value.empty() &&
                   (node.value.back() == 'f' || node.value.back() == 'F')
                       ? Type::floatType() : Type::doubleType());
            break;
        case LiteralKind::Character: record(node, Type::charType()); break;
        case LiteralKind::String: record(node, Type::stringType()); break;
        case LiteralKind::Boolean: record(node, Type::boolType()); break;
        }
    }

    void visit(const StreamOutputNode& node) override {
        for (const auto& value : node.values) {
            if (!value) continue;
            const auto* identifier = dynamic_cast<const IdentifierNode*>(value.get());
            if (identifier && (identifier->name == "endl" || identifier->name == "std::endl")) {
                continue;
            }
            const Type type = visitExpression(value);
            if (!type.isError() && type.isVoid()) {
                error(value->location, "SEM014", "cannot stream a void expression to output");
            }
        }
    }

    void visit(const StreamInputNode& node) override {
        for (const auto& target : node.targets) {
            if (!target) continue;
            const auto* identifier = dynamic_cast<const IdentifierNode*>(target.get());
            if (!identifier) {
                error(target->location, "SEM014", "stream input target must be a variable");
                continue;
            }
            Symbol* symbol = assignableIdentifier(*identifier);
            if (symbol && (symbol->type.isVoid() || symbol->type.isError())) {
                error(identifier->location, "SEM014",
                      "stream input target has invalid type " + typeName(symbol->type));
            }
        }
    }

    void visit(const PreprocessorNode&) override {}
    void visit(const UsingNamespaceNode&) override {}
};

SemanticAnalyzer::SemanticAnalyzer() : impl_(std::make_unique<Impl>()) {}
SemanticAnalyzer::~SemanticAnalyzer() = default;
SemanticAnalyzer::SemanticAnalyzer(SemanticAnalyzer&&) noexcept = default;
SemanticAnalyzer& SemanticAnalyzer::operator=(SemanticAnalyzer&&) noexcept = default;

bool SemanticAnalyzer::analyze(const ProgramNode& program, const std::string& sourceName) {
    return impl_->analyze(program, sourceName);
}

const SymbolTable& SemanticAnalyzer::symbolTable() const { return impl_->symbols; }
const std::vector<Diagnostic>& SemanticAnalyzer::diagnostics() const { return impl_->diagnostics; }

} // namespace optiq::cpp
