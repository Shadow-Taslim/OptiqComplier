#include <fstream>
#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <string>

#include "optiq/cpp/ast_printer.hpp"
#include "optiq/cpp/backend.hpp"
#include "optiq/cpp/lexer.hpp"
#include "optiq/cpp/parser.hpp"
#include "optiq/cpp/semantic.hpp"
#include "optiq/cpp/optimizer.hpp"
#include "optiq/cpp/symbol_table.hpp"
#include "optiq/cpp/tac.hpp"
#include "optiq/cpp/toolchain.hpp"

namespace {

enum class Mode { Tokens, Parse, Ast, Symbols, Semantic, Check, Tac, Optimize, Assembly, Executable };

void printUsage(std::ostream& output) {
    output << "Usage: optiq_cpp [MODE] [--optimized] [-o OUTPUT] [--driver G++] <source-file>\n"
              "       optiq_cpp [MODE] [--optimized] [-o OUTPUT] [--driver G++] < source-file\n"
              "\n"
              "Process the documented OptiQ C/C++ common subset.\n"
              "Semantic analysis is a separate phase after successful parsing.\n"
              "\n"
              "Options:\n"
              "  --tokens   Display the token table (the default output mode)\n"
              "  --parse    Validate syntax and report lexer/parser status\n"
              "  --ast      Parse and print the AST\n"
              "  --symbols  Run semantic analysis and print the scoped symbol table\n"
              "  --semantic Run semantic analysis and display diagnostics\n"
              "  --check    Run the complete frontend through semantic validation\n"
              "  --tac      Generate and display structured Three Address Code (TAC)\n"
              "  --optimize Generate and display optimized TAC (original: --tac)\n"
              "  --asm      Emit x86-64 Windows GNU assembly (.s); -o writes a file\n"
              "  --exe      Assemble and link a Windows executable with MinGW g++\n"
              "  --optimized  Feed optimized TAC to --asm or --exe\n"
              "  --driver G++  Select the MinGW-w64 compiler driver (default: g++ or OPTIQ_CXX)\n"
              "  -o OUTPUT  Assembly or executable output path\n"
              "  --help     Display this help text\n";
}

void printTokens(const std::vector<optiq::cpp::Token>& tokens) {
    std::cout << std::left << std::setw(22) << "TOKEN TYPE"
              << std::setw(32) << "LEXEME"
              << std::setw(10) << "LINE" << "COLUMN\n";

    for (const auto& token : tokens) {
        std::cout << std::left << std::setw(22) << optiq::cpp::tokenTypeName(token.type)
                  << std::setw(32) << token.lexeme
                  << std::setw(10) << token.location.line << token.location.column << '\n';
    }
}

void printDiagnostic(const std::string& sourceName, const char* category,
                     const optiq::cpp::Diagnostic& diagnostic) {
    const std::string& file = diagnostic.filename.empty() ? sourceName : diagnostic.filename;
    std::cerr << file << ':' << diagnostic.line << ':' << diagnostic.column
              << ": " << category << ": " << diagnostic.message << '\n';
}

void printSemanticDiagnostic(const std::string& sourceName,
                             const optiq::cpp::Diagnostic& diagnostic) {
    const std::string& file = diagnostic.filename.empty() ? sourceName : diagnostic.filename;
    std::cerr << file << ':' << diagnostic.line << ':' << diagnostic.column << ": error["
              << diagnostic.code << "]: " << diagnostic.message << '\n';
    if (!diagnostic.related.message.empty()) {
        const std::string& relatedFile = diagnostic.related.filename.empty()
            ? file : diagnostic.related.filename;
        std::cerr << relatedFile << ':' << diagnostic.related.line << ':'
                  << diagnostic.related.column << ": note: "
                  << diagnostic.related.message << '\n';
    }
}

int runParser(const std::string& source, const std::string& sourceName, Mode mode,
              const std::string& outputPath, const std::string& compilerDriver,
              bool optimizedBackendInput) {
    const auto result = optiq::cpp::parse(source, sourceName);
    for (const auto& diagnostic : result.lexicalDiagnostics) {
        printDiagnostic(sourceName, "lexical error", diagnostic);
    }
    for (const auto& diagnostic : result.syntaxDiagnostics) {
        printDiagnostic(sourceName, "syntax error", diagnostic);
    }

    if (!result.success()) {
        std::cout << "OptiQ Compiler\n\n"
                  << "Source: " << sourceName << '\n'
                  << "Lexer: " << (result.lexicalDiagnostics.empty() ? "SUCCESS" : "FAILED")
                  << '\n'
                  << "Parser: "
                  << (result.lexicalDiagnostics.empty() ? "FAILED" : "NOT RUN") << '\n'
                  << "AST: NOT GENERATED\n";
        if (mode == Mode::Symbols || mode == Mode::Semantic || mode == Mode::Check ||
            mode == Mode::Tac || mode == Mode::Optimize || mode == Mode::Assembly ||
            mode == Mode::Executable) {
            std::cout << "Symbol Table: NOT GENERATED\nSemantic Analysis: NOT RUN\n";
        }
        return 2;
    }

    if (mode == Mode::Ast) {
        optiq::cpp::printAst(*result.program, std::cout);
        return 0;
    }

    if (mode == Mode::Parse) {
        std::cout << "OptiQ Compiler\n\n"
                  << "Source: " << sourceName << '\n'
                  << "Lexer: SUCCESS\n"
                  << "Parser: SUCCESS\n"
                  << "AST: GENERATED\n\n"
                  << "Syntax analysis completed successfully.\n";
        return 0;
    }

    optiq::cpp::SemanticAnalyzer analyzer;
    const bool semanticSuccess = analyzer.analyze(*result.program, sourceName);
    for (const auto& diagnostic : analyzer.diagnostics()) {
        printSemanticDiagnostic(sourceName, diagnostic);
    }

    if (mode == Mode::Symbols) {
        optiq::cpp::printSymbolTable(analyzer.symbolTable(), std::cout);
        std::cout << "\nSemantic Analysis: " << (semanticSuccess ? "SUCCESS" : "FAILED") << '\n';
        return semanticSuccess ? 0 : 3;
    }

    if (mode == Mode::Tac || mode == Mode::Optimize || mode == Mode::Assembly || mode == Mode::Executable) {
        if (!semanticSuccess) return 3;
        try {
        auto tac = optiq::cpp::generateTac(*result.program, analyzer.symbolTable());
        if (mode == Mode::Optimize || optimizedBackendInput) tac = optiq::cpp::optimizeTac(tac);
        if (mode == Mode::Optimize) optiq::cpp::printTac(tac, std::cout);
        else if (mode == Mode::Tac) optiq::cpp::printTac(tac, std::cout);
        else if (mode == Mode::Assembly) {
            if (outputPath.empty()) std::cout << optiq::cpp::emitWindowsX64Assembly(tac, {sourceName});
            else {
                optiq::cpp::writeAssemblyFile(tac, outputPath, sourceName);
                std::cout << "Assembly written to " << outputPath << '\n';
            }
        } else {
            std::filesystem::path executable = outputPath;
            if (executable.empty()) {
                if (sourceName == "<stdin>") {
                    std::cerr << "Error: --exe with stdin requires -o OUTPUT\n";
                    return 1;
                }
                executable = std::filesystem::path("build/output") /
                    (std::filesystem::path(sourceName).stem().string() + ".exe");
            }
            optiq::cpp::buildWindowsExecutable(tac, executable, compilerDriver, sourceName);
            std::cout << "Executable written to " << executable.string() << '\n';
        }
        return 0;
        } catch (const std::exception& error) {
            const char* phase = (mode == Mode::Assembly || mode == Mode::Executable)
                ? "Backend/toolchain error: " : "TAC error: ";
            std::cerr << phase << error.what() << '\n';
            return 1;
        }
    }

    std::cout << "OptiQ Compiler\n\n"
              << "Source: " << sourceName << '\n'
              << "Lexer: SUCCESS\n"
              << "Parser: SUCCESS\n"
              << "AST: GENERATED\n"
              << "Symbol Table: GENERATED\n"
              << "Semantic Analysis: " << (semanticSuccess ? "SUCCESS" : "FAILED") << "\n\n";
    if (semanticSuccess) {
        std::cout << "No semantic errors found.\n";
        return 0;
    }
    std::cout << analyzer.diagnostics().size() << " semantic error(s) found.\n";
    return 3;
}

} // namespace

int main(int argc, char** argv) {
    try {
        Mode mode = Mode::Tokens;
        bool modeSelected = false;
        bool optimizedBackendInput = false;
        std::string path;
        std::string outputPath;
        const char* configuredDriver = std::getenv("OPTIQ_CXX");
        std::string compilerDriver = configuredDriver && *configuredDriver ? configuredDriver : "g++";
        for (int i = 1; i < argc; ++i) {
            const std::string argument = argv[i];
            if (argument == "--help" || argument == "-h") {
                printUsage(std::cout);
                return 0;
            }

            if (argument == "--optimized") { optimizedBackendInput = true; continue; }
            if (argument == "-o" || argument == "--output" || argument == "--driver") {
                if (i + 1 >= argc) {
                    std::cerr << "Error: " << argument << " requires a value\n";
                    return 1;
                }
                const std::string value = argv[++i];
                if (argument == "--driver") compilerDriver = value;
                else outputPath = value;
                continue;
            }

            Mode requestedMode = mode;
            bool isMode = true;
            if (argument == "--tokens") requestedMode = Mode::Tokens;
            else if (argument == "--parse") requestedMode = Mode::Parse;
            else if (argument == "--ast") requestedMode = Mode::Ast;
            else if (argument == "--symbols") requestedMode = Mode::Symbols;
            else if (argument == "--semantic") requestedMode = Mode::Semantic;
            else if (argument == "--check") requestedMode = Mode::Check;
            else if (argument == "--tac") requestedMode = Mode::Tac;
            else if (argument == "--optimize") requestedMode = Mode::Optimize;
            else if (argument == "--asm") requestedMode = Mode::Assembly;
            else if (argument == "--exe") requestedMode = Mode::Executable;
            else isMode = false;

            if (isMode) {
                if (modeSelected && requestedMode != mode) {
                    std::cerr << "Error: compiler modes are mutually exclusive\n";
                    return 1;
                }
                mode = requestedMode;
                modeSelected = true;
                continue;
            }

            if (!argument.empty() && argument.front() == '-') {
                std::cerr << "Error: unknown option '" << argument << "'\n";
                return 1;
            }
            if (!path.empty()) {
                std::cerr << "Error: more than one source file was provided\n";
                printUsage(std::cerr);
                return 1;
            }
            path = argument;
        }

        std::string source;
        if (path.empty()) {
            source.assign(std::istreambuf_iterator<char>(std::cin),
                          std::istreambuf_iterator<char>());
        } else {
            std::ifstream input(path, std::ios::binary);
            if (!input) {
                std::cerr << "Error: unable to open source file '" << path << "'\n";
                return 1;
            }
            source.assign(std::istreambuf_iterator<char>(input),
                          std::istreambuf_iterator<char>());
        }

        const std::string sourceName = path.empty() ? "<stdin>" : path;
        if (optimizedBackendInput && mode != Mode::Assembly && mode != Mode::Executable) {
            std::cerr << "Error: --optimized is only valid with --asm or --exe\n";
            return 1;
        }
        if (!outputPath.empty() && mode != Mode::Assembly && mode != Mode::Executable) {
            std::cerr << "Error: -o is only valid with --asm or --exe\n";
            return 1;
        }
        if (mode != Mode::Tokens) return runParser(source, sourceName, mode, outputPath,
                                                    compilerDriver, optimizedBackendInput);

        const auto result = optiq::cpp::tokenize(source);
        printTokens(result.tokens);
        for (const auto& diagnostic : result.diagnostics) {
            std::cerr << "Lexical error at line " << diagnostic.line << ", column "
                      << diagnostic.column << ": " << diagnostic.message << '\n';
        }
        return result.success() ? 0 : 2;
    } catch (const std::exception& error) {
        std::cerr << "Internal error: " << error.what() << '\n';
        return 1;
    }
}
