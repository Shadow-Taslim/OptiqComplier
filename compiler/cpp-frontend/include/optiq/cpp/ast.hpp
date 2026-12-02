#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "optiq/cpp/token.hpp"

namespace optiq::cpp {

enum class NodeKind {
    Program,
    FunctionDeclaration,
    FunctionDefinition,
    Parameter,
    VariableDeclaration,
    BlockStatement,
    IfStatement,
    WhileStatement,
    ForStatement,
    DoWhileStatement,
    ReturnStatement,
    BreakStatement,
    ContinueStatement,
    ExpressionStatement,
    EmptyStatement,
    ErrorStatement,
    AssignmentExpression,
    BinaryExpression,
    UnaryExpression,
    FunctionCall,
    Identifier,
    Literal,
    StreamOutput,
    StreamInput,
    Preprocessor,
    UsingNamespace
};

class ASTVisitor;
class ProgramNode;
class FunctionDeclarationNode;
class FunctionDefinitionNode;
class ParameterNode;
class VariableDeclarationNode;
class BlockStatementNode;
class ExpressionStatementNode;
class EmptyStatementNode;
class ErrorStatementNode;
class IfStatementNode;
class WhileStatementNode;
class ForStatementNode;
class DoWhileStatementNode;
class ReturnStatementNode;
class BreakStatementNode;
class ContinueStatementNode;
class AssignmentExpressionNode;
class BinaryExpressionNode;
class UnaryExpressionNode;
class FunctionCallNode;
class IdentifierNode;
class LiteralNode;
class StreamOutputNode;
class StreamInputNode;
class PreprocessorNode;
class UsingNamespaceNode;

class Node {
public:
    Node(NodeKind kind, SourceLocation location) : kind(kind), location(std::move(location)) {}
    virtual ~Node() = default;

    Node(const Node&) = delete;
    Node& operator=(const Node&) = delete;
    Node(Node&&) = delete;
    Node& operator=(Node&&) = delete;

    virtual void accept(ASTVisitor& visitor) const = 0;

    NodeKind kind;
    SourceLocation location;
};

using ASTNode = Node;
using NodePtr = std::unique_ptr<Node>;
using NodeList = std::vector<NodePtr>;

class Expression : public Node {
public:
    using Node::Node;
};

class Statement : public Node {
public:
    using Node::Node;
};

class Declaration : public Node {
public:
    using Node::Node;
};

class ProgramNode final : public Node {
public:
    ProgramNode() : Node(NodeKind::Program, SourceLocation{}) {}
    void accept(ASTVisitor& visitor) const override;
    NodeList declarations;
};

using TranslationUnitNode = ProgramNode;

class ParameterNode final : public Declaration {
public:
    ParameterNode(SourceLocation location, std::string typeName, std::string name)
        : Declaration(NodeKind::Parameter, std::move(location)), typeName(std::move(typeName)),
          name(std::move(name)) {}

    void accept(ASTVisitor& visitor) const override;
    std::string typeName;
    std::string name;
};

class FunctionDeclarationNode : public Declaration {
public:
    FunctionDeclarationNode(NodeKind kind, SourceLocation location,
                            std::string returnType, std::string name,
                            NodeList parameters)
        : Declaration(kind, std::move(location)), returnType(std::move(returnType)),
          name(std::move(name)), parameters(std::move(parameters)) {}

    FunctionDeclarationNode(SourceLocation location, std::string returnType,
                            std::string name, NodeList parameters)
        : FunctionDeclarationNode(NodeKind::FunctionDeclaration, std::move(location),
                                  std::move(returnType), std::move(name),
                                  std::move(parameters)) {}

    void accept(ASTVisitor& visitor) const override;
    std::string returnType;
    std::string name;
    NodeList parameters;
};

class FunctionDefinitionNode final : public FunctionDeclarationNode {
public:
    FunctionDefinitionNode(SourceLocation location, std::string returnType,
                           std::string name, NodeList parameters, NodePtr body)
        : FunctionDeclarationNode(NodeKind::FunctionDefinition, std::move(location),
                                  std::move(returnType), std::move(name),
                                  std::move(parameters)),
          body(std::move(body)) {}

    void accept(ASTVisitor& visitor) const override;
    NodePtr body;
};

class VariableDeclarationNode final : public Statement {
public:
    VariableDeclarationNode(SourceLocation location, std::string name,
                            NodePtr initializer = nullptr)
        : Statement(NodeKind::VariableDeclaration, std::move(location)), name(std::move(name)),
          initializer(std::move(initializer)) {}

    void accept(ASTVisitor& visitor) const override;
    std::string typeName;
    std::string name;
    NodePtr initializer;
};

class BlockStatementNode final : public Statement {
public:
    explicit BlockStatementNode(SourceLocation location)
        : Statement(NodeKind::BlockStatement, std::move(location)) {}

    void accept(ASTVisitor& visitor) const override;
    NodeList statements;
};

class ExpressionStatementNode final : public Statement {
public:
    ExpressionStatementNode(SourceLocation location, NodePtr expression)
        : Statement(NodeKind::ExpressionStatement, std::move(location)),
          expression(std::move(expression)) {}

    void accept(ASTVisitor& visitor) const override;
    NodePtr expression;
};

class EmptyStatementNode final : public Statement {
public:
    explicit EmptyStatementNode(SourceLocation location)
        : Statement(NodeKind::EmptyStatement, std::move(location)) {}
    void accept(ASTVisitor& visitor) const override;
};

class ErrorStatementNode final : public Statement {
public:
    explicit ErrorStatementNode(SourceLocation location)
        : Statement(NodeKind::ErrorStatement, std::move(location)) {}
    void accept(ASTVisitor& visitor) const override;
};

class IfStatementNode final : public Statement {
public:
    IfStatementNode(SourceLocation location, NodePtr condition, NodePtr thenBranch,
                    NodePtr elseBranch = nullptr)
        : Statement(NodeKind::IfStatement, std::move(location)), condition(std::move(condition)),
          thenBranch(std::move(thenBranch)), elseBranch(std::move(elseBranch)) {}

    void accept(ASTVisitor& visitor) const override;
    NodePtr condition;
    NodePtr thenBranch;
    NodePtr elseBranch;
};

class WhileStatementNode final : public Statement {
public:
    WhileStatementNode(SourceLocation location, NodePtr condition, NodePtr body)
        : Statement(NodeKind::WhileStatement, std::move(location)), condition(std::move(condition)),
          body(std::move(body)) {}

    void accept(ASTVisitor& visitor) const override;
    NodePtr condition;
    NodePtr body;
};

class ForStatementNode final : public Statement {
public:
    ForStatementNode(SourceLocation location, NodePtr initialization,
                     NodePtr condition, NodePtr update, NodePtr body)
        : Statement(NodeKind::ForStatement, std::move(location)),
          initialization(std::move(initialization)), condition(std::move(condition)),
          update(std::move(update)), body(std::move(body)) {}

    void accept(ASTVisitor& visitor) const override;
    NodePtr initialization;
    NodePtr condition;
    NodePtr update;
    NodePtr body;
};

class DoWhileStatementNode final : public Statement {
public:
    DoWhileStatementNode(SourceLocation location, NodePtr body, NodePtr condition)
        : Statement(NodeKind::DoWhileStatement, std::move(location)), body(std::move(body)),
          condition(std::move(condition)) {}

    void accept(ASTVisitor& visitor) const override;
    NodePtr body;
    NodePtr condition;
};

class ReturnStatementNode final : public Statement {
public:
    ReturnStatementNode(SourceLocation location, NodePtr expression = nullptr)
        : Statement(NodeKind::ReturnStatement, std::move(location)),
          expression(std::move(expression)) {}

    void accept(ASTVisitor& visitor) const override;
    NodePtr expression;
};

class BreakStatementNode final : public Statement {
public:
    explicit BreakStatementNode(SourceLocation location)
        : Statement(NodeKind::BreakStatement, std::move(location)) {}
    void accept(ASTVisitor& visitor) const override;
};

class ContinueStatementNode final : public Statement {
public:
    explicit ContinueStatementNode(SourceLocation location)
        : Statement(NodeKind::ContinueStatement, std::move(location)) {}
    void accept(ASTVisitor& visitor) const override;
};

class IdentifierNode final : public Expression {
public:
    IdentifierNode(SourceLocation location, std::string name)
        : Expression(NodeKind::Identifier, std::move(location)), name(std::move(name)) {}

    void accept(ASTVisitor& visitor) const override;
    std::string name;
};

enum class LiteralKind { Integer, Floating, Character, String, Boolean };

class LiteralNode final : public Expression {
public:
    LiteralNode(SourceLocation location, LiteralKind literalKind, std::string value)
        : Expression(NodeKind::Literal, std::move(location)), literalKind(literalKind),
          value(std::move(value)) {}

    void accept(ASTVisitor& visitor) const override;
    LiteralKind literalKind;
    std::string value;
};

class UnaryExpressionNode final : public Expression {
public:
    UnaryExpressionNode(SourceLocation location, std::string operation,
                        NodePtr operand, bool prefix)
        : Expression(NodeKind::UnaryExpression, std::move(location)),
          operation(std::move(operation)), operand(std::move(operand)), prefix(prefix) {}

    void accept(ASTVisitor& visitor) const override;
    std::string operation;
    NodePtr operand;
    bool prefix;
};

class BinaryExpressionNode final : public Expression {
public:
    BinaryExpressionNode(SourceLocation location, std::string operation,
                         NodePtr left, NodePtr right)
        : Expression(NodeKind::BinaryExpression, std::move(location)),
          operation(std::move(operation)), left(std::move(left)), right(std::move(right)) {}

    void accept(ASTVisitor& visitor) const override;
    std::string operation;
    NodePtr left;
    NodePtr right;
};

class AssignmentExpressionNode final : public Expression {
public:
    AssignmentExpressionNode(SourceLocation location, std::string operation,
                             NodePtr target, NodePtr value)
        : Expression(NodeKind::AssignmentExpression, std::move(location)),
          operation(std::move(operation)), target(std::move(target)),
          value(std::move(value)) {}

    void accept(ASTVisitor& visitor) const override;
    std::string operation;
    NodePtr target;
    NodePtr value;
};

class FunctionCallNode final : public Expression {
public:
    FunctionCallNode(SourceLocation location, NodePtr callee, NodeList arguments)
        : Expression(NodeKind::FunctionCall, std::move(location)), callee(std::move(callee)),
          arguments(std::move(arguments)) {}

    void accept(ASTVisitor& visitor) const override;
    NodePtr callee;
    NodeList arguments;
};

class StreamOutputNode final : public Statement {
public:
    StreamOutputNode(SourceLocation location, std::string stream, NodePtr firstValue)
        : Statement(NodeKind::StreamOutput, std::move(location)), stream(std::move(stream)) {
        values.push_back(std::move(firstValue));
    }

    void accept(ASTVisitor& visitor) const override;
    std::string stream;
    NodeList values;
};

class StreamInputNode final : public Statement {
public:
    StreamInputNode(SourceLocation location, std::string stream, NodePtr firstTarget)
        : Statement(NodeKind::StreamInput, std::move(location)), stream(std::move(stream)) {
        targets.push_back(std::move(firstTarget));
    }

    void accept(ASTVisitor& visitor) const override;
    std::string stream;
    NodeList targets;
};

class PreprocessorNode final : public Node {
public:
    PreprocessorNode(SourceLocation location, std::string directive)
        : Node(NodeKind::Preprocessor, std::move(location)), directive(std::move(directive)) {}

    void accept(ASTVisitor& visitor) const override;
    std::string directive;
};

class UsingNamespaceNode final : public Node {
public:
    UsingNamespaceNode(SourceLocation location, std::string name)
        : Node(NodeKind::UsingNamespace, std::move(location)), name(std::move(name)) {}

    void accept(ASTVisitor& visitor) const override;
    std::string name;
};

class ASTVisitor {
public:
    virtual ~ASTVisitor() = default;
    virtual void visit(const ProgramNode&) = 0;
    virtual void visit(const FunctionDeclarationNode&) = 0;
    virtual void visit(const FunctionDefinitionNode&) = 0;
    virtual void visit(const ParameterNode&) = 0;
    virtual void visit(const VariableDeclarationNode&) = 0;
    virtual void visit(const BlockStatementNode&) = 0;
    virtual void visit(const ExpressionStatementNode&) = 0;
    virtual void visit(const EmptyStatementNode&) = 0;
    virtual void visit(const ErrorStatementNode&) = 0;
    virtual void visit(const IfStatementNode&) = 0;
    virtual void visit(const WhileStatementNode&) = 0;
    virtual void visit(const ForStatementNode&) = 0;
    virtual void visit(const DoWhileStatementNode&) = 0;
    virtual void visit(const ReturnStatementNode&) = 0;
    virtual void visit(const BreakStatementNode&) = 0;
    virtual void visit(const ContinueStatementNode&) = 0;
    virtual void visit(const AssignmentExpressionNode&) = 0;
    virtual void visit(const BinaryExpressionNode&) = 0;
    virtual void visit(const UnaryExpressionNode&) = 0;
    virtual void visit(const FunctionCallNode&) = 0;
    virtual void visit(const IdentifierNode&) = 0;
    virtual void visit(const LiteralNode&) = 0;
    virtual void visit(const StreamOutputNode&) = 0;
    virtual void visit(const StreamInputNode&) = 0;
    virtual void visit(const PreprocessorNode&) = 0;
    virtual void visit(const UsingNamespaceNode&) = 0;
};

// Applies a filename to every node after parsing; tokenization remains filename-independent.
void setSourceFilename(Node& root, const std::string& filename);
const char* nodeKindName(NodeKind kind);
const char* literalKindName(LiteralKind kind);

} // namespace optiq::cpp
