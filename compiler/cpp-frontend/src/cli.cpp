#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <string>

#include "optiq/cpp/ast_printer.hpp"
#include "optiq/cpp/lexer.hpp"
#include "optiq/cpp/parser.hpp"
#include "optiq/cpp/semantic.hpp"
#include "optiq/cpp/optimizer.hpp"
#include "optiq/cpp/symbol_table.hpp"
#include "optiq/cpp/tac.hpp"

namespace {

enum class Mode { Tokens, Parse, Ast, Symbols, Semantic, Check, Tac, Optimize };

void printUsage(std::ostream& output) {
    output << "Usage: optiq_cpp [--tokens|--parse|--ast|--symbols|--semantic|--check|--tac|--optimize] <source-file>\n"
              "       optiq_cpp [--tokens|--parse|--ast|--symbols|--semantic|--check|--tac|--optimize] < source-file\n"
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

int runParser(const std::string& source, const std::string& sourceName, Mode mode) {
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
            mode == Mode::Tac || mode == Mode::Optimize) {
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

    if (mode == Mode::Tac || mode == Mode::Optimize) {
        if (!semanticSuccess) return 3;
        const auto original = optiq::cpp::generateTac(*result.program, analyzer.symbolTable());
        if (mode == Mode::Optimize)
            optiq::cpp::printTac(optiq::cpp::optimizeTac(original), std::cout);
        else
            optiq::cpp::printTac(original, std::cout);
        return 0;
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
        std::string path;
        for (int i = 1; i < argc; ++i) {
            const std::string argument = argv[i];
            if (argument == "--help" || argument == "-h") {
                printUsage(std::cout);
                return 0;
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
        if (mode != Mode::Tokens) return runParser(source, sourceName, mode);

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
