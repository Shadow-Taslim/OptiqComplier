#pragma once

#include <optional>
#include <iosfwd>
#include <cstddef>
#include <string>
#include <vector>

#include "optiq/cpp/type.hpp"

namespace optiq::cpp {

enum class OperandKind { Variable, Temporary, Literal, Label, Function };
struct Operand {
    OperandKind kind = OperandKind::Literal;
    std::string value;
    std::size_t scopeId = 0;
    Type type = Type::errorType();
};

enum class TacInstructionKind {
    FunctionBegin, FunctionEnd, Declare, Assign, Unary, Binary, Label,
    Jump, BranchFalse, BranchTrue, Parameter, Call, Return, Read, Write
};

struct TacInstruction {
    TacInstructionKind kind = TacInstructionKind::Assign;
    std::optional<Operand> result;
    std::optional<Operand> first;
    std::optional<Operand> second;
    std::string operation;
    std::string function;
    Type type = Type::errorType();
    std::size_t argumentCount = 0;
};

struct TacProgram { std::vector<TacInstruction> instructions; };

// Generate TAC only for a semantically valid program. The semantic symbol table
// supplies stable scope identities for source variables. Translation-unit
// declarations and their initializers precede all FunctionBegin/FunctionEnd
// regions; these top-level instructions describe global storage initialization.
// Consumers must preserve that distinction when laying out global storage and
// arranging execution of dynamic initializers.
TacProgram generateTac(const class ProgramNode& program, const class SymbolTable& symbols);
void printTac(const TacProgram& program, std::ostream& output);
std::string tacToString(const TacProgram& program);

} // namespace optiq::cpp
