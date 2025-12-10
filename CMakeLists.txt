cmake_minimum_required(VERSION 3.28)
project(CodeGeneration)

set(CMAKE_CXX_STANDARD 20)

# Source directory
set(SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_executable(CodeGeneration
        ${SRC_DIR}/main.cpp
        ${SRC_DIR}/Lexer.cpp
        ${SRC_DIR}/parser.cpp
        src/Instruction.h
)

# So #include "Lexer.h", "parser.h", "Token.h" works
target_include_directories(CodeGeneration PRIVATE ${SRC_DIR})
