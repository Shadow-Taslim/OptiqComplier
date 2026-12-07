cmake_minimum_required(VERSION 3.20)

project(OptiqCppFrontend VERSION 0.4.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(OPTIQ_CPP_BUILD_TESTS "Build OptiQ C/C++ frontend tests" ON)

find_package(FLEX 2.6 REQUIRED)
find_package(BISON 3.8 REQUIRED)
FLEX_TARGET(CppLexer src/lexer.l ${CMAKE_CURRENT_BINARY_DIR}/cpp_lexer.cpp)
BISON_TARGET(CppParser src/parser.y ${CMAKE_CURRENT_BINARY_DIR}/cpp_parser.cpp
    DEFINES_FILE ${CMAKE_CURRENT_BINARY_DIR}/cpp_parser.hpp
    COMPILE_FLAGS "-Wall")
set_source_files_properties(${FLEX_CppLexer_OUTPUTS} PROPERTIES LANGUAGE CXX)

add_library(optiq_cpp_lexer
    src/token.cpp
    src/scanner_state.cpp
    src/lexer.cpp
    ${FLEX_CppLexer_OUTPUTS}
)
target_include_directories(optiq_cpp_lexer
    PUBLIC include
    PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}
)

add_library(optiq_cpp_parser
    src/ast.cpp
    src/ast_printer.cpp
    src/parser.cpp
    ${BISON_CppParser_OUTPUTS}
)
target_include_directories(optiq_cpp_parser
    PUBLIC include
    PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}
)
target_link_libraries(optiq_cpp_parser PUBLIC optiq_cpp_lexer)

add_library(optiq_cpp_semantic
    src/type.cpp
    src/symbol_table.cpp
    src/semantic.cpp
)
target_include_directories(optiq_cpp_semantic PUBLIC include)
target_link_libraries(optiq_cpp_semantic PUBLIC optiq_cpp_parser)

add_library(optiq_cpp_tac src/tac.cpp)
target_include_directories(optiq_cpp_tac PUBLIC include)
target_link_libraries(optiq_cpp_tac PUBLIC optiq_cpp_semantic)

add_library(optiq_cpp_optimizer src/optimizer.cpp)
target_include_directories(optiq_cpp_optimizer PUBLIC include)
target_link_libraries(optiq_cpp_optimizer PUBLIC optiq_cpp_tac)

add_library(optiq_cpp_backend
    src/backend.cpp
    src/toolchain.cpp
)
target_include_directories(optiq_cpp_backend PUBLIC include)
target_link_libraries(optiq_cpp_backend PUBLIC optiq_cpp_tac)

add_executable(optiq_cpp src/cli.cpp)
target_link_libraries(optiq_cpp PRIVATE optiq_cpp_parser optiq_cpp_semantic optiq_cpp_tac optiq_cpp_optimizer optiq_cpp_backend)

if(OPTIQ_CPP_BUILD_TESTS)
    enable_testing()

    add_executable(optiq_cpp_lexer_tests ../../tests/cpp-frontend/lexer_tests.cpp)
    target_link_libraries(optiq_cpp_lexer_tests PRIVATE optiq_cpp_lexer)

    foreach(test_name IN ITEMS
        keywords
        identifiers
        integer_literals
        floating_literals
        character_literals
        string_literals
        arithmetic_operators
        relational_operators
        logical_operators
        assignment_operators
        increment_decrement
        bitwise_operators
        delimiters
        comments
        preprocessor
        invalid_characters
        malformed_literals
        source_locations
    )
        add_test(NAME cpp_${test_name} COMMAND optiq_cpp_lexer_tests ${test_name})
    endforeach()

    add_executable(optiq_cpp_parser_tests ../../tests/cpp-frontend/parser_tests.cpp)
    target_link_libraries(optiq_cpp_parser_tests PRIVATE optiq_cpp_parser)

    foreach(test_name IN ITEMS
        positive_empty_translation_unit
        positive_main_function
        positive_variable_declarations
        positive_variable_initialization
        positive_arithmetic_expressions
        positive_relational_expressions
        positive_logical_expressions
        positive_nested_expressions
        positive_if_statement
        positive_if_else_statement
        positive_while_loop
        positive_for_loop
        positive_do_while_loop
        positive_function_definition
        positive_function_call
        positive_return_statement
        positive_nested_blocks
        positive_increment_decrement
        positive_cout_syntax
        positive_cin_syntax
        positive_qualified_stream_syntax
        positive_include_directives
        positive_namespace_declaration
        negative_missing_semicolon
        negative_missing_closing_brace
        negative_missing_opening_parenthesis
        negative_invalid_expression
        negative_incomplete_assignment
        negative_invalid_function_declaration
        negative_incorrect_parameter_syntax
        negative_invalid_for_loop
        negative_invalid_stream_insertion
        negative_unexpected_token
        negative_malformed_nested_expression
        negative_invalid_control_flow
        operator_precedence
        assignment_associativity
        ast_source_locations
        error_recovery
        type_restrictions
    )
        add_test(NAME cpp_parser_${test_name} COMMAND optiq_cpp_parser_tests ${test_name})
    endforeach()

    add_executable(optiq_cpp_ast_tests ../../tests/cpp-frontend/ast_tests.cpp)
    target_link_libraries(optiq_cpp_ast_tests PRIVATE optiq_cpp_parser)
    foreach(test_name IN ITEMS
        simple_program
        variable_declaration
        function
        binary_expression
        unary_expression
        if_statement
        while_loop
        for_loop
        function_call
        return_statement
        nested_block
        stream_operation
    )
        add_test(NAME cpp_ast_${test_name} COMMAND optiq_cpp_ast_tests ${test_name})
    endforeach()

    add_executable(optiq_cpp_semantic_tests ../../tests/cpp-frontend/semantic_tests.cpp)
    target_link_libraries(optiq_cpp_semantic_tests PRIVATE optiq_cpp_semantic)
    foreach(test_name IN ITEMS
        valid_declaration
        undeclared_variable
        duplicate_declaration
        valid_assignment
        invalid_assignment
        valid_arithmetic
        invalid_arithmetic
        valid_logical
        invalid_logical
        valid_relational
        valid_numeric_conversion
        invalid_numeric_conversion
        valid_function_call
        incorrect_argument_count
        incorrect_argument_type
        valid_return
        invalid_return_type
        invalid_condition_type
        valid_nested_scope
        invalid_nested_scope_access
        forward_function_call
        duplicate_function_definition
        valid_break_continue
        invalid_break_continue
        void_return_value
        nonvoid_missing_return
    )
        add_test(NAME cpp_semantic_${test_name} COMMAND optiq_cpp_semantic_tests ${test_name})
    endforeach()

    add_executable(optiq_cpp_symbol_table_tests ../../tests/cpp-frontend/symbol_table_tests.cpp)
    target_link_libraries(optiq_cpp_symbol_table_tests PRIVATE optiq_cpp_semantic)
    foreach(test_name IN ITEMS
        global_declarations
        function_scope
        nested_block_scope
        scope_entry_exit
        variable_lookup
        parent_scope_lookup
        same_scope_redeclaration
        legal_nested_shadowing
        function_registration
        parameter_registration
    )
        add_test(NAME cpp_symbols_${test_name} COMMAND optiq_cpp_symbol_table_tests ${test_name})
    endforeach()

    add_executable(optiq_cpp_tac_tests ../../tests/cpp-frontend/tac_tests.cpp)
    target_link_libraries(optiq_cpp_tac_tests PRIVATE optiq_cpp_tac)
    add_test(NAME cpp_tac_generation COMMAND optiq_cpp_tac_tests)

    add_executable(optiq_cpp_optimizer_tests ../../tests/cpp-frontend/optimizer_tests.cpp)
    target_link_libraries(optiq_cpp_optimizer_tests PRIVATE optiq_cpp_optimizer)
    add_test(NAME cpp_tac_optimizations COMMAND optiq_cpp_optimizer_tests)

    add_executable(optiq_cpp_backend_tests ../../tests/cpp-frontend/backend_tests.cpp)
    target_link_libraries(optiq_cpp_backend_tests PRIVATE optiq_cpp_backend)
    add_test(NAME cpp_backend_assembly COMMAND optiq_cpp_backend_tests)

    add_test(NAME cpp_cli_sample
        COMMAND ${CMAKE_COMMAND}
            -DCLI=$<TARGET_FILE:optiq_cpp>
            -DSOURCE_FILE=${PROJECT_SOURCE_DIR}/../../examples/cpp-subset/01-full.cpp
            -P ${PROJECT_SOURCE_DIR}/../../tests/cpp-frontend/cli_sample_test.cmake
    )

    add_test(NAME cpp_cli_invalid
        COMMAND ${CMAKE_COMMAND}
            -DCLI=$<TARGET_FILE:optiq_cpp>
            -DSOURCE_FILE=${PROJECT_SOURCE_DIR}/../../examples/cpp-subset/02-lexical-errors.cpp
            -P ${PROJECT_SOURCE_DIR}/../../tests/cpp-frontend/cli_invalid_test.cmake
    )

    add_test(NAME cpp_cli_parse_sample
        COMMAND ${CMAKE_COMMAND}
            -DCLI=$<TARGET_FILE:optiq_cpp>
            -DSOURCE_FILE=${PROJECT_SOURCE_DIR}/../../examples/cpp-subset/03-parser-full.cpp
            -P ${PROJECT_SOURCE_DIR}/../../tests/cpp-frontend/cli_parse_test.cmake
    )

    add_test(NAME cpp_cli_ast_sample
        COMMAND ${CMAKE_COMMAND}
            -DCLI=$<TARGET_FILE:optiq_cpp>
            -DSOURCE_FILE=${PROJECT_SOURCE_DIR}/../../examples/cpp-subset/03-parser-full.cpp
            -P ${PROJECT_SOURCE_DIR}/../../tests/cpp-frontend/cli_ast_test.cmake
    )

    add_test(NAME cpp_cli_syntax_error
        COMMAND ${CMAKE_COMMAND}
            -DCLI=$<TARGET_FILE:optiq_cpp>
            -DSOURCE_FILE=${PROJECT_SOURCE_DIR}/../../examples/cpp-subset/04-syntax-errors.cpp
            -P ${PROJECT_SOURCE_DIR}/../../tests/cpp-frontend/cli_syntax_error_test.cmake
    )

    add_test(NAME cpp_cli_symbols
        COMMAND ${CMAKE_COMMAND}
            -DCLI=$<TARGET_FILE:optiq_cpp>
            -DSOURCE_FILE=${PROJECT_SOURCE_DIR}/../../examples/cpp-subset/05-semantic-valid.cpp
            -DMODE=--symbols "-DEXPECT=SYMBOL TABLE" -DEXPECTED_EXIT=0
            -P ${PROJECT_SOURCE_DIR}/../../tests/cpp-frontend/cli_semantic_test.cmake
    )
    add_test(NAME cpp_cli_semantic
        COMMAND ${CMAKE_COMMAND}
            -DCLI=$<TARGET_FILE:optiq_cpp>
            -DSOURCE_FILE=${PROJECT_SOURCE_DIR}/../../examples/cpp-subset/05-semantic-valid.cpp
            -DMODE=--semantic "-DEXPECT=No semantic errors found" -DEXPECTED_EXIT=0
            -P ${PROJECT_SOURCE_DIR}/../../tests/cpp-frontend/cli_semantic_test.cmake
    )
    add_test(NAME cpp_cli_check
        COMMAND ${CMAKE_COMMAND}
            -DCLI=$<TARGET_FILE:optiq_cpp>
            -DSOURCE_FILE=${PROJECT_SOURCE_DIR}/../../examples/cpp-subset/05-semantic-valid.cpp
            -DMODE=--check "-DEXPECT=Semantic Analysis: SUCCESS" -DEXPECTED_EXIT=0
            -P ${PROJECT_SOURCE_DIR}/../../tests/cpp-frontend/cli_semantic_test.cmake
    )
    add_test(NAME cpp_cli_semantic_error
        COMMAND ${CMAKE_COMMAND}
            -DCLI=$<TARGET_FILE:optiq_cpp>
            -DSOURCE_FILE=${PROJECT_SOURCE_DIR}/../../examples/cpp-subset/06-semantic-errors.cpp
            -DMODE=--semantic -DEXPECT=SEM002 -DEXPECTED_EXIT=3
            -P ${PROJECT_SOURCE_DIR}/../../tests/cpp-frontend/cli_semantic_test.cmake
    )

    add_test(NAME cpp_cli_help COMMAND optiq_cpp --help)
    set_tests_properties(cpp_cli_help PROPERTIES
        PASS_REGULAR_EXPRESSION "Usage: optiq_cpp"
    )
    add_test(NAME cpp_cli_tac
        COMMAND ${CMAKE_COMMAND}
            -DCLI=$<TARGET_FILE:optiq_cpp>
            -DSOURCE_FILE=${PROJECT_SOURCE_DIR}/../../examples/cpp-subset/07-tac-control-flow.cpp
            -P ${PROJECT_SOURCE_DIR}/../../tests/cpp-frontend/cli_tac_test.cmake
    )
    add_test(NAME cpp_cli_optimize
        COMMAND ${CMAKE_COMMAND}
            -DCLI=$<TARGET_FILE:optiq_cpp>
            -DSOURCE_FILE=${PROJECT_SOURCE_DIR}/../../examples/cpp-subset/07-tac-control-flow.cpp
            -P ${PROJECT_SOURCE_DIR}/../../tests/cpp-frontend/cli_optimize_test.cmake
    )
    add_test(NAME cpp_cli_assembly
        COMMAND ${CMAKE_COMMAND}
            -DCLI=$<TARGET_FILE:optiq_cpp>
            -DSOURCE_FILE=${PROJECT_SOURCE_DIR}/../../examples/cpp-subset/08-backend-smoke.cpp
            -DOUTPUT_FILE=${CMAKE_CURRENT_BINARY_DIR}/backend-smoke.s
            -P ${PROJECT_SOURCE_DIR}/../../tests/cpp-frontend/cli_assembly_test.cmake
    )
    if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 8)
        add_test(NAME cpp_cli_executable
            COMMAND ${CMAKE_COMMAND}
                -DCLI=$<TARGET_FILE:optiq_cpp>
                -DSOURCE_FILE=${PROJECT_SOURCE_DIR}/../../examples/cpp-subset/08-backend-smoke.cpp
                -DOUTPUT_FILE=${CMAKE_CURRENT_BINARY_DIR}/backend-smoke.exe
                -DWORKING_DIRECTORY=${CMAKE_CURRENT_BINARY_DIR}
                -DEXPECT_EXIT=42
                -DEXPECT_OUTPUT=answer=42:1.75
                -DOPTIMIZED=ON
                -P ${PROJECT_SOURCE_DIR}/../../tests/cpp-frontend/cli_executable_test.cmake
        )
        add_test(NAME cpp_cli_executable_unoptimized
            COMMAND ${CMAKE_COMMAND}
                -DCLI=$<TARGET_FILE:optiq_cpp>
                -DSOURCE_FILE=${PROJECT_SOURCE_DIR}/../../examples/cpp-subset/08-backend-smoke.cpp
                -DOUTPUT_FILE=${CMAKE_CURRENT_BINARY_DIR}/backend-smoke-unoptimized.exe
                -DWORKING_DIRECTORY=${CMAKE_CURRENT_BINARY_DIR}
                -DEXPECT_EXIT=42
                -DEXPECT_OUTPUT=answer=42:1.75
                -DOPTIMIZED=OFF
                -P ${PROJECT_SOURCE_DIR}/../../tests/cpp-frontend/cli_executable_test.cmake
        )
        add_test(NAME cpp_cli_stream_input
            COMMAND ${CMAKE_COMMAND}
                -DCLI=$<TARGET_FILE:optiq_cpp>
                -DSOURCE_FILE=${PROJECT_SOURCE_DIR}/../../examples/cpp-subset/09-backend-input.cpp
                -DOUTPUT_FILE=${CMAKE_CURRENT_BINARY_DIR}/backend-input.exe
                -DWORKING_DIRECTORY=${CMAKE_CURRENT_BINARY_DIR}
                -DINPUT_TEXT=21
                -DEXPECT_EXIT=0
                -DEXPECT_OUTPUT=42
                -P ${PROJECT_SOURCE_DIR}/../../tests/cpp-frontend/cli_executable_test.cmake
        )
    endif()
endif()
