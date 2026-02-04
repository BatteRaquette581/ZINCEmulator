#include <assembler.hpp>

#include <format>
#include <iostream>

#include <crc32.hpp>
#include <emulator.hpp>

using namespace assembler;
using namespace emulator;


bool assembler::assemble(const char *source) {
    char c;
    size_t char_i = 0;
    std::unordered_map<std::string, size_t> labels;
    std::unordered_map<size_t, std::string> unresolved_labels;
    std::string line;
    size_t line_i = 1;
    size_t offset = 0;
    while ((c = source[char_i++]) != '\0') {
        if (c == '\n') {
            if (!line.empty() && assemble_line(line, line_i++, offset, labels, unresolved_labels)) {
                return true;
            }
            if ((offset += 8) >= BUFFER_SIZE) {
                std::cerr << "program size exceeds RAM buffer size" << std::endl;
                break;
            }
            line.clear();
        } else {
            line.push_back(c);
        }
    }
    if (!line.empty() && assemble_line(line, line_i++, offset, labels, unresolved_labels)) {
        return true;
    }

    bool unknown_label_found = false;
    for (auto kv : unresolved_labels) {
        if (labels.contains(kv.second)) {
            write_u16((uint16_t) kv.first, (uint16_t) labels[kv.second]);
        } else {
            std::cerr << std::format("unknown label '{}' at {}", kv.second, kv.first) << std::endl;
            unknown_label_found = true;
        }
    }
    if (unknown_label_found) return true;

    write_u16(offset += 8, 19);
    loaded = true;
    return false;
}

#define assert_valid_identifier(s) if (s.empty()) return true;
#define assert_valid_value(v) if (v == INVALID_VALUE) return true;
#define check_immediate_a(v) (v & IMMEDIATE_FLAG ? IMMEDIATE_A_MASK : 0)
#define check_immediate_b(v) (v & IMMEDIATE_FLAG ? IMMEDIATE_B_MASK : 0)
#define check_immediate_c(v) (v & IMMEDIATE_FLAG ? IMMEDIATE_C_MASK : 0)
#define get_value(v) ((uint16_t) (v & 0b1111111111111111))
#define skip_unneeded_characters(string, column) while (!string.empty() && (string.front() == ' ' || string.front() == ',' || string.front() == ':')) { \
    string.erase(string.begin()); \
    column++; \
}
#define trivial_a(name, instruction) case crc32(name): { \
    size_t a = parse_value(line, line_i, column_i); \
    assert_valid_value(a); \
    write_u16(offset,     instruction | check_immediate_a(a)); \
    write_u16(offset + 2, get_value(a)); \
    break; \
}
#define trivial_abc(name, instruction) case crc32(name): { \
    size_t a = parse_value(line, line_i, column_i); \
    assert_valid_value(a); \
    size_t b = parse_value(line, line_i, column_i); \
    assert_valid_value(b); \
    size_t c = parse_register(line, line_i, column_i); \
    assert_valid_value(c); \
    write_u16(offset,     instruction | check_immediate_a(a) | check_immediate_b(b)); \
    write_u16(offset + 2, get_value(a)); \
    write_u16(offset + 4, get_value(b)); \
    write_u16(offset + 6, c); \
    break; \
}
#define trivial_jump(name, instruction) case crc32(name): { \
    size_t a = parse_value(line, line_i, column_i); \
    assert_valid_value(a); \
    size_t b = parse_value(line, line_i, column_i); \
    assert_valid_value(b); \
    bool is_label_address = false; \
    size_t c = parse_address(line, line_i, column_i, labels, is_label_address); \
    if (is_label_address) { \
        std::string label(*((std::string*) c)); \
        unresolved_labels[offset + 6] = label; \
        delete (std::string*) c; \
    } else { \
        assert_valid_value(c); \
    } \
    write_u16(offset,     instruction | check_immediate_a(a) | check_immediate_b(b) | check_immediate_c(c)); \
    write_u16(offset + 2, get_value(a)); \
    write_u16(offset + 4, get_value(b)); \
    write_u16(offset + 6, c); \
    break; \
}

bool assembler::assemble_line(std::string line, const size_t line_i, size_t &offset, std::unordered_map<std::string, size_t> &labels, std::unordered_map<size_t, std::string> &unresolved_labels) {
    size_t column_i = 1;
    std::string instruction = parse_identifier(line, line_i, column_i);
    assert_valid_identifier(instruction);

    switch (crc32(instruction)) {
        case crc32("label"): {
            std::string label = parse_identifier(line, line_i, column_i);
            assert_valid_identifier(label);
            if (labels.contains(label)) {
                std::cerr << std::format("[{}:{}] redefined label '{}'", line_i, column_i, label) << std::endl;
                return true;
            }
            labels[label] = offset >> 3;
            offset -= 8;
            break;
        }
        case crc32("mov"): {
            size_t value = parse_value(line, line_i, column_i);
            assert_valid_value(value);
            size_t register_value = parse_register(line, line_i, column_i);
            assert_valid_value(register_value);
            write_u16(offset,     0 | check_immediate_a(value));
            write_u16(offset + 2, get_value(value));
            write_u16(offset + 4, register_value);
            break;
        }
        trivial_abc("add", 1)
        trivial_abc("sub", 2)
        case crc32("mul"): {
            size_t a = parse_value(line, line_i, column_i);
            assert_valid_value(a);
            size_t b = parse_value(line, line_i, column_i);
            assert_valid_value(b);
            write_u16(offset,     3 | check_immediate_a(a) | check_immediate_b(b));
            write_u16(offset + 2, get_value(a));
            write_u16(offset + 4, get_value(b));
            break;
        }
        trivial_abc("and", 4)
        trivial_abc("or",  5)
        trivial_abc("xor", 6)
        case crc32("not"): {
            size_t a = parse_value(line, line_i, column_i);
            assert_valid_value(a);
            size_t b = parse_register(line, line_i, column_i);
            assert_valid_value(b);
            write_u16(offset,     7 | check_immediate_a(a));
            write_u16(offset + 2, get_value(a));
            write_u16(offset + 4, b);
            break;
        }
        case crc32("jmp"): {
            bool is_label_address = false;
            size_t addr = parse_address(line, line_i, column_i, labels, is_label_address);
            if (is_label_address) {
                std::string label(*((std::string*) addr));
                unresolved_labels[offset + 6] = label;
                delete (std::string*) addr;
            } else {
                assert_valid_value(addr);
            }
            write_u16(offset,     8 | check_immediate_c(addr));
            write_u16(offset + 6, get_value(addr));
            break;
        }
        trivial_jump("jml",  9)
        trivial_jump("jmle", 10)
        trivial_jump("jmb",  11)
        trivial_jump("jmbe", 12)
        trivial_jump("jme",  13)
        trivial_jump("jmne", 14)
        case crc32("save"): {
            size_t address = parse_value(line, line_i, column_i);
            assert_valid_value(address);
            size_t value = parse_value(line, line_i, column_i);
            assert_valid_value(value);
            write_u16(offset,     15 | check_immediate_a(address) | check_immediate_b(value));
            write_u16(offset + 2, get_value(address));
            write_u16(offset + 4, get_value(value));
            break;
        }
        case crc32("load"): {
            size_t address = parse_value(line, line_i, column_i);
            assert_valid_value(address);
            size_t destination = parse_register(line, line_i, column_i);
            assert_valid_value(destination);
            write_u16(offset,     16 | check_immediate_a(address));
            write_u16(offset + 2, get_value(address));
            write_u16(offset + 4, destination);
            break;
        }
        trivial_a("push", 17)
        trivial_a("pop",  18)
        case crc32("halt"): {
            write_u16(offset, 19);
            break;
        }
        trivial_abc("shl", 20)
        trivial_abc("shr", 21)
        trivial_a("int", 22)
        case crc32("dsave"): {
            size_t address = parse_value(line, line_i, column_i);
            assert_valid_value(address);
            size_t a = parse_value(line, line_i, column_i);
            assert_valid_value(a);
            size_t b = parse_value(line, line_i, column_i);
            assert_valid_value(b);
            write_u16(offset,     23 | check_immediate_a(address) | check_immediate_b(a) | check_immediate_c(b));
            write_u16(offset + 2, get_value(address));
            write_u16(offset + 4, get_value(a));
            write_u16(offset + 6, get_value(b));
            break;
        }
        case crc32(";"): {
            break;
        }
        default: {
            std::cerr << std::format("[{}] unknown instruction '{}'", line_i, instruction) << std::endl;
            return true;
        }
    }

    return false;
}

size_t get_register_number(const std::string &register_name) {
    switch (crc32(register_name)) {
        case crc32("A"):  return 0;
        case crc32("B"):  return 1;
        case crc32("C"):  return 2;
        case crc32("D"):  return 3;
        case crc32("IP"): return 4;
        case crc32("SS"): return 5;
        case crc32("SO"): return 6;
        case crc32("MS"): return 7;
        case crc32("VS"): return 8;
        case crc32("I"):  return 9;
        case crc32("O"):  return 10;
        case crc32("ST"): return 11;
        default:          return INVALID_VALUE;
    }
}

size_t assembler::parse_address(std::string &line, const size_t line_i, size_t &column_i, const std::unordered_map<std::string, size_t> &labels, bool &is_label_address) {
    if (line.empty()) {
        std::cerr << std::format("[{}:{}] expected address", line_i, column_i) << std::endl;
        return INVALID_VALUE;
    }

    char c = line.front();
    if ('0' <= c && c <= '9') {
        return parse_literal(line, line_i, column_i);
    } else {
        std::string identifier = parse_identifier(line, line_i, column_i);
        if (identifier.empty()) return INVALID_VALUE;
        size_t register_number = get_register_number(identifier);
        if (register_number != INVALID_VALUE) {
            return register_number;
        } else if (labels.contains(identifier)) {
            return labels.at(identifier) | IMMEDIATE_FLAG;
        } else {
            is_label_address = true;
            std::string *heap_identifier = new std::string(identifier);
            return (size_t) heap_identifier;
        }
    }
}

std::string assembler::parse_identifier(std::string &line, const size_t line_i, size_t &column_i) {
    if (line.empty()) {
        std::cerr << std::format("[{}:{}] expected identifier", line_i, column_i) << std::endl;
        return "";
    }

    skip_unneeded_characters(line, column_i);
    std::string identifier;
    char c = line.front();
    line.erase(line.begin());
    column_i++;
    if (!(('a' <= c && c <= 'z') || ('A' <= c && c <= 'Z') || c == ';')) {
        std::cerr << std::format("[{}:{}] invalid identifier name {}", line_i, column_i, c) << std::endl;
        return "";
    }
    identifier.push_back(c);
    
    if (!line.empty()) {
        c = line.front();
        while (('a' <= c && c <= 'z') || ('A' <= c && c <= 'Z') || ('0' <= c && c <= '9')|| c == ';' || c == '_') {
            line.erase(line.begin());
            column_i++;
            identifier.push_back(c);
            if (line.empty()) break;
            c = line.front();
        }
    }
    skip_unneeded_characters(line, column_i);
    return identifier;
}

size_t assembler::parse_literal(std::string &line, const size_t line_i, size_t &column_i) {
    if (line.empty()) {
        std::cerr << std::format("[{}:{}] expected number literal", line_i, column_i) << std::endl;
        return INVALID_VALUE;
    }

    skip_unneeded_characters(line, column_i);
    char c = line.front();
    std::string number;
    while ('0' <= c && c <= '9') {
        line.erase(line.begin());
        column_i++;
        number.push_back(c);
        if (line.empty()) break;
        c = line.front();
    }

    if (number.empty()) {
        std::cerr << std::format("[{}:{}] expected number literal", line_i, column_i) << std::endl;
        return INVALID_VALUE;
    }
    if (number.length() > 5) {
        std::cerr << std::format("[{}:{}] number literal cannot be more than 65535", line_i, column_i) << std::endl;
        return INVALID_VALUE;
    }
    size_t n = std::stoull(number);
    if (n > 65535) {
        std::cerr << std::format("[{}:{}] number literal cannot be more than 65535", line_i, column_i) << std::endl;
        return INVALID_VALUE;
    }
    skip_unneeded_characters(line, column_i);
    return n | IMMEDIATE_FLAG;
}

size_t assembler::parse_register(std::string &line, const size_t line_i, size_t &column_i) {
    if (line.empty()) {
        std::cerr << std::format("[{}:{}] expected register", line_i, column_i) << std::endl;
        return INVALID_VALUE;
    }

    skip_unneeded_characters(line, column_i);
    char c = line.front();
    std::string register_name;
    while ('A' <= c && c <= 'Z') {
        line.erase(line.begin());
        column_i++;
        register_name.push_back(c);
        if (line.empty()) break;
        c = line.front();
    }

    skip_unneeded_characters(line, column_i);
    size_t register_number = get_register_number(register_name);
    if (register_number == INVALID_VALUE) {
        std::cerr << std::format("[{}:{}] invalid register {}", line_i, column_i, register_name) << std::endl;
    }
    return register_number;
}

size_t assembler::parse_value(std::string &line, const size_t line_i, size_t &column_i) {
    if (line.empty()) {
        std::cerr << std::format("[{}:{}] expected value", line_i, column_i) << std::endl;
        return INVALID_VALUE;
    }

    char c = line.front();
    if ('0' <= c && c <= '9') {
        return parse_literal(line, line_i, column_i);
    } else {
        return parse_register(line, line_i, column_i);
    }
}
