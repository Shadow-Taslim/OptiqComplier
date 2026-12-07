#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

#include "optiq/cpp/backend.hpp"

using namespace optiq::cpp;

namespace {
Operand value(OperandKind kind, std::string text, Type type, std::size_t scope = 0) {
    return {kind, std::move(text), scope, type};
}
TacInstruction ins(TacInstructionKind kind) {
    TacInstruction result;
    result.kind = kind;
    return result;
}
bool contains(const std::string& text, const std::string& fragment) {
    return text.find(fragment) != std::string::npos;
}
}

int main() {
    TacProgram program;
    auto begin = ins(TacInstructionKind::FunctionBegin);
    begin.function = "main";
    begin.type = Type::intType();
    program.instructions.push_back(begin);

    auto declare = ins(TacInstructionKind::Declare);
    declare.result = value(OperandKind::Variable, "x", Type::intType(), 1);
    declare.type = Type::intType();
    program.instructions.push_back(declare);

    auto assign = ins(TacInstructionKind::Assign);
    assign.result = *declare.result;
    assign.first = value(OperandKind::Literal, "2", Type::intType());
    program.instructions.push_back(assign);

    auto add = ins(TacInstructionKind::Binary);
    add.result = value(OperandKind::Temporary, "t1", Type::intType());
    add.first = *declare.result;
    add.second = value(OperandKind::Literal, "3", Type::intType());
    add.operation = "+";
    program.instructions.push_back(add);

    auto writeText = ins(TacInstructionKind::Write);
    writeText.first = value(OperandKind::Literal, "\"answer=\"", Type::stringType());
    program.instructions.push_back(writeText);
    auto writeValue = ins(TacInstructionKind::Write);
    writeValue.first = *add.result;
    program.instructions.push_back(writeValue);

    auto ret = ins(TacInstructionKind::Return);
    ret.first = *add.result;
    program.instructions.push_back(ret);
    auto end = ins(TacInstructionKind::FunctionEnd);
    end.function = "main";
    program.instructions.push_back(end);

    const auto assembly = emitWindowsX64Assembly(program);
    if (!contains(assembly, ".intel_syntax noprefix") || !contains(assembly, "main:") ||
        !contains(assembly, "add eax, r10d") || !contains(assembly, "call printf") ||
        !contains(assembly, ".Lfmt_out_int:") || !contains(assembly, "call printf")) {
        std::cerr << "backend output omitted expected x64 lowering:\n" << assembly;
        return EXIT_FAILURE;
    }

    TacProgram unsupported = program;
    for (auto& instruction : unsupported.instructions) {
        if (instruction.kind == TacInstructionKind::Binary) instruction.operation = "**";
    }
    try {
        (void)emitWindowsX64Assembly(unsupported);
        std::cerr << "backend accepted an unsupported operator\n";
        return EXIT_FAILURE;
    } catch (const std::runtime_error& error) {
        if (std::string(error.what()).find("unsupported integer binary operator") == std::string::npos) {
            std::cerr << "unexpected backend error: " << error.what() << '\n';
            return EXIT_FAILURE;
        }
    }

    TacProgram externalCall;
    auto mainBegin = ins(TacInstructionKind::FunctionBegin);
    mainBegin.function = "main";
    mainBegin.type = Type::intType();
    externalCall.instructions.push_back(mainBegin);
    auto call = ins(TacInstructionKind::Call);
    call.function = "external_only";
    call.result = value(OperandKind::Temporary, "t1", Type::intType());
    externalCall.instructions.push_back(call);
    auto mainEnd = ins(TacInstructionKind::FunctionEnd);
    mainEnd.function = "main";
    externalCall.instructions.push_back(mainEnd);
    try {
        (void)emitWindowsX64Assembly(externalCall);
        std::cerr << "backend accepted a call with no TAC signature\n";
        return EXIT_FAILURE;
    } catch (const std::runtime_error& error) {
        if (std::string(error.what()).find("signature is not present") == std::string::npos) {
            std::cerr << "unexpected unresolved-call error: " << error.what() << '\n';
            return EXIT_FAILURE;
        }
    }

    TacProgram globalProgram;
    auto global = ins(TacInstructionKind::Declare);
    global.result = value(OperandKind::Variable, "answer", Type::intType());
    global.type = Type::intType();
    globalProgram.instructions.push_back(global);
    auto globalAdd = ins(TacInstructionKind::Binary);
    globalAdd.result = value(OperandKind::Temporary, "global_init", Type::intType());
    globalAdd.first = value(OperandKind::Literal, "40", Type::intType());
    globalAdd.second = value(OperandKind::Literal, "2", Type::intType());
    globalAdd.operation = "+";
    globalProgram.instructions.push_back(globalAdd);
    auto globalStore = ins(TacInstructionKind::Assign);
    globalStore.result = *global.result;
    globalStore.first = *globalAdd.result;
    globalProgram.instructions.push_back(globalStore);
    const auto globalAssembly = emitWindowsX64Assembly(globalProgram);
    if (!contains(globalAssembly, ".long 42") || contains(globalAssembly, ".CRT$XCU")) {
        std::cerr << "constant global initializer was not emitted as static data:\n" << globalAssembly;
        return EXIT_FAILURE;
    }

    TacProgram inputProgram;
    auto inputBegin = ins(TacInstructionKind::FunctionBegin);
    inputBegin.function = "main";
    inputBegin.type = Type::intType();
    inputProgram.instructions.push_back(inputBegin);
    auto inputDeclare = ins(TacInstructionKind::Declare);
    inputDeclare.result = value(OperandKind::Variable, "input", Type::intType(), 1);
    inputDeclare.type = Type::intType();
    inputProgram.instructions.push_back(inputDeclare);
    auto inputRead = ins(TacInstructionKind::Read);
    inputRead.result = *inputDeclare.result;
    inputProgram.instructions.push_back(inputRead);
    auto inputReturn = ins(TacInstructionKind::Return);
    inputReturn.first = value(OperandKind::Literal, "0", Type::intType());
    inputProgram.instructions.push_back(inputReturn);
    auto inputEnd = ins(TacInstructionKind::FunctionEnd);
    inputEnd.function = "main";
    inputProgram.instructions.push_back(inputEnd);
    const auto inputAssembly = emitWindowsX64Assembly(inputProgram);
    const auto flushCall = inputAssembly.find("call fflush");
    const auto scanfFormat = inputAssembly.find("lea rcx, [rip + .Lfmt_in_int]", flushCall);
    if (flushCall == std::string::npos || scanfFormat == std::string::npos) {
        std::cerr << "input lowering did not restore scanf's format argument after fflush:\n" << inputAssembly;
        return EXIT_FAILURE;
    }

    TacProgram stringInput;
    auto read = ins(TacInstructionKind::Read);
    read.result = value(OperandKind::Variable, "text", Type::stringType(), 1);
    stringInput.instructions.push_back(read);
    try {
        (void)emitWindowsX64Assembly(stringInput);
        std::cerr << "backend accepted unbounded string input\n";
        return EXIT_FAILURE;
    } catch (const std::runtime_error& error) {
        if (std::string(error.what()).find("bounded buffer") == std::string::npos) {
            std::cerr << "unexpected string-input error: " << error.what() << '\n';
            return EXIT_FAILURE;
        }
    }

    std::cout << "backend assembly tests passed\n";
    return EXIT_SUCCESS;
}
