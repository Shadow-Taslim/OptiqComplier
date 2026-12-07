#include <cstdlib>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <utility>

#include "optiq/cpp/optimizer.hpp"

using namespace optiq::cpp;

namespace {
int failures = 0;

Operand variable(std::string name, std::size_t scope = 1, Type type = Type::intType()) {
    return {OperandKind::Variable, std::move(name), scope, type};
}
Operand temporary(std::string name, Type type = Type::intType()) {
    return {OperandKind::Temporary, std::move(name), 0, type};
}
Operand constant(std::string value, Type type = Type::intType()) {
    return {OperandKind::Literal, std::move(value), 0, type};
}
Operand label(std::string value) { return {OperandKind::Label, std::move(value), 0, Type::errorType()}; }
TacInstruction instruction(TacInstructionKind kind,
                           std::optional<Operand> result = {},
                           std::optional<Operand> first = {},
                           std::optional<Operand> second = {},
                           std::string operation = {}) {
    TacInstruction value; value.kind=kind; value.result=std::move(result);
    value.first=std::move(first); value.second=std::move(second);
    value.operation=std::move(operation); return value;
}
void check(bool condition, const std::string& name) {
    if (!condition) { std::cerr << "FAIL: " << name << '\n'; ++failures; }
}
bool has(const TacProgram& program, TacInstructionKind kind) {
    for (const auto& i : program.instructions) if (i.kind == kind) return true;
    return false;
}
bool hasWrite(const TacProgram& program, const Operand& operand) {
    for (const auto& i : program.instructions)
        if (i.kind == TacInstructionKind::Write && i.first &&
            i.first->kind == operand.kind && i.first->value == operand.value &&
            i.first->scopeId == operand.scopeId) return true;
    return false;
}
}

int main() {
    {
        TacProgram input;
        input.instructions = {
            instruction(TacInstructionKind::Binary, temporary("t1"), constant("2"), constant("3"), "+"),
            instruction(TacInstructionKind::Write, {}, temporary("t1"))};
        const auto optimized = optimizeTac(input);
        check(input.instructions[0].kind == TacInstructionKind::Binary, "optimizer leaves original TAC unchanged");
        check(!has(optimized, TacInstructionKind::Binary) &&
              hasWrite(optimized, constant("5")), "constant folding and propagation");
    }
    {
        TacProgram input;
        input.instructions = {
            instruction(TacInstructionKind::Assign, variable("x"), constant("4")),
            instruction(TacInstructionKind::Binary, temporary("sum"), variable("x"), constant("3"), "+"),
            instruction(TacInstructionKind::Write, {}, temporary("sum"))};
        const auto optimized = optimizeTac(input);
        check(hasWrite(optimized, constant("7")), "constant propagated through a variable");
    }
    {
        TacProgram input;
        input.instructions = {
            instruction(TacInstructionKind::Assign, temporary("copy"), variable("x")),
            instruction(TacInstructionKind::Write, {}, temporary("copy"))};
        const auto optimized = optimizeTac(input);
        check(hasWrite(optimized, variable("x")), "copy propagation");
        check(!has(optimized, TacInstructionKind::Assign), "dead copied temporary removed");
    }
    {
        TacProgram input;
        input.instructions = {
            instruction(TacInstructionKind::Binary, temporary("unused"), constant("9"), constant("4"), "-"),
            instruction(TacInstructionKind::Write, {}, constant("kept", Type::stringType()))};
        const auto optimized = optimizeTac(input);
        check(!has(optimized, TacInstructionKind::Binary), "dead pure computation eliminated");
        check(has(optimized, TacInstructionKind::Write), "side-effecting output retained");
    }
    {
        TacProgram input;
        input.instructions = {
            instruction(TacInstructionKind::Binary, temporary("t"), variable("x"), constant("0"), "+"),
            instruction(TacInstructionKind::Write, {}, temporary("t"))};
        const auto optimized = optimizeTac(input);
        check(hasWrite(optimized, variable("x")), "algebraic identity");
    }
    {
        TacProgram input;
        input.instructions = {
            instruction(TacInstructionKind::Jump, label("exit")),
            instruction(TacInstructionKind::Write, {}, constant("unreachable", Type::stringType())),
            instruction(TacInstructionKind::Label, label("exit")),
            instruction(TacInstructionKind::Return)};
        const auto optimized = optimizeTac(input);
        check(!has(optimized, TacInstructionKind::Write), "unreachable instructions removed");
        check(has(optimized, TacInstructionKind::Label) && has(optimized, TacInstructionKind::Return),
              "branch target and return retained");
    }
    {
        TacProgram input;
        input.instructions = {
            instruction(TacInstructionKind::Jump, label("missing")),
            instruction(TacInstructionKind::Write, {}, constant("keep", Type::stringType()))};
        const auto optimized = optimizeTac(input);
        check(has(optimized, TacInstructionKind::Write),
              "invalid branch targets disable unsafe CFG deletion");
    }
    {
        TacProgram input;
        input.instructions = {
            instruction(TacInstructionKind::Binary, temporary("div"), constant("8"), constant("0"), "/"),
            instruction(TacInstructionKind::Write, {}, temporary("div"))};
        const auto optimized = optimizeTac(input);
        check(has(optimized, TacInstructionKind::Binary), "division by zero is not folded");
    }
    {
        TacProgram input;
        input.instructions = {
            instruction(TacInstructionKind::Binary, temporary("overflow"),
                constant(std::to_string(std::numeric_limits<std::int64_t>::max())), constant("1"), "+"),
            instruction(TacInstructionKind::Write, {}, temporary("overflow"))};
        const auto optimized = optimizeTac(input);
        check(has(optimized, TacInstructionKind::Binary), "signed overflow is not folded");
    }
    {
        TacProgram input;
        input.instructions = {
            instruction(TacInstructionKind::Assign, variable("asFloat", 1, Type::floatType()), constant("2", Type::intType())),
            instruction(TacInstructionKind::Write, {}, variable("asFloat", 1, Type::floatType()))};
        const auto optimized = optimizeTac(input);
        check(hasWrite(optimized, variable("asFloat", 1, Type::floatType())),
              "widening assignment is not propagated across types");
    }
    {
        TacProgram input;
        input.instructions = {
            instruction(TacInstructionKind::Assign, variable("x", 1), constant("11")),
            instruction(TacInstructionKind::Assign, variable("x", 2), constant("22")),
            instruction(TacInstructionKind::Write, {}, variable("x", 1))};
        const auto optimized = optimizeTac(input);
        check(hasWrite(optimized, constant("11")), "scope-aware propagation does not mix shadowed variables");
    }
    {
        TacProgram input;
        input.instructions = {
            instruction(TacInstructionKind::Assign, variable("global", 0), constant("5")),
            instruction(TacInstructionKind::Call, temporary("callResult"), {}, {}, "mutateGlobal"),
            instruction(TacInstructionKind::Write, {}, variable("global", 0)),
            instruction(TacInstructionKind::Read, variable("input", 1)),
            instruction(TacInstructionKind::Write, {}, variable("input", 1))};
        input.instructions[1].argumentCount = 0;
        const auto optimized = optimizeTac(input);
        check(has(optimized, TacInstructionKind::Call) && has(optimized, TacInstructionKind::Read),
              "call and input side effects retained");
        check(hasWrite(optimized, variable("global", 0)), "global fact invalidated across call");
        check(has(optimized, TacInstructionKind::Write), "writes remain observable");
    }
    {
        TacProgram input;
        input.instructions = {
            instruction(TacInstructionKind::BranchFalse, label("take"), constant("false", Type::boolType())),
            instruction(TacInstructionKind::Write, {}, constant("skip", Type::stringType())),
            instruction(TacInstructionKind::Label, label("take")),
            instruction(TacInstructionKind::Return)};
        const auto optimized = optimizeTac(input);
        check(!has(optimized, TacInstructionKind::Write), "constant branch resolves control flow");
    }
    {
        TacProgram input;
        input.instructions = {
            instruction(TacInstructionKind::FunctionBegin, {}, {}, {}, "loop"),
            instruction(TacInstructionKind::Label, label("head")),
            instruction(TacInstructionKind::BranchFalse, label("done"), variable("condition", 1, Type::boolType())),
            instruction(TacInstructionKind::Binary, temporary("next"), variable("i"), constant("1"), "+"),
            instruction(TacInstructionKind::Assign, variable("i"), temporary("next")),
            instruction(TacInstructionKind::Jump, label("head")),
            instruction(TacInstructionKind::Label, label("done")),
            instruction(TacInstructionKind::Return),
            instruction(TacInstructionKind::FunctionEnd, {}, {}, {}, "loop")};
        const auto optimized = optimizeTac(input);
        check(has(optimized, TacInstructionKind::BranchFalse) && has(optimized, TacInstructionKind::Jump),
              "loop control-flow edges remain intact");
        check(has(optimized, TacInstructionKind::Label), "loop labels remain valid branch targets");
    }
    {
        TacProgram input;
        input.instructions = {
            instruction(TacInstructionKind::FunctionBegin, {}, {}, {}, "first"),
            instruction(TacInstructionKind::Assign, variable("g", 0), constant("1")),
            instruction(TacInstructionKind::FunctionEnd, {}, {}, {}, "first"),
            instruction(TacInstructionKind::FunctionBegin, {}, {}, {}, "second"),
            instruction(TacInstructionKind::Write, {}, variable("g", 0)),
            instruction(TacInstructionKind::FunctionEnd, {}, {}, {}, "second")};
        const auto optimized = optimizeTac(input);
        check(hasWrite(optimized, variable("g", 0)), "facts do not cross function boundaries");
    }

    if (failures) return EXIT_FAILURE;
    std::cout << "TAC optimizer tests passed\n";
    return EXIT_SUCCESS;
}
