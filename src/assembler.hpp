#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

#include <config.hpp>


namespace assembler {
    bool assemble(const char *source);
    bool assemble_line(std::string line, const size_t line_i, size_t &offset, std::unordered_map<std::string, size_t> &labels, std::unordered_map<size_t, std::string> &unresolved_labels);

    #define     INVALID_VALUE    0b0010000000000000000
    #define     IMMEDIATE_FLAG   0b0100000000000000000
    #define     UNRESOLVED_LABEL 0b1000000000000000000
    size_t      parse_address(std::string &line, const size_t line_i, size_t &column_i, const std::unordered_map<std::string, size_t> &labels, bool &is_label_address);
    std::string parse_identifier(std::string &line, const size_t line_i, size_t &column_i);
    size_t      parse_literal(std::string &line, const size_t line_i, size_t &column_i);
    size_t      parse_register(std::string &line, const size_t line_i, size_t &column_i);
    size_t      parse_value(std::string &line, const size_t line_i, size_t &column_i);
}
