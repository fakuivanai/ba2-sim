// SPDX-License-Identifier: GPL-3.0-or-later
// Encoding and operand conventions come from the unchanged vendor table:
// https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/binutils-2.22-ba-r33675.tar.xz
// Archive members bfd/ba-isa-ba2.c and bfd/ba-isa.c, operand_val/swizzle_bits.
#include "decoder.hpp"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace ba2 {
namespace {

struct Field {
    char letter;
    unsigned width;
    unsigned shift;
    bool reverse;
    bool signed_value;
    std::uint64_t mask;
};

struct Spec {
    std::string_view name;
    std::string_view execution;
    std::string_view format;
    unsigned length;
    std::uint64_t mask;
    std::uint64_t pattern;
    std::span<const Field> fields;
};

#include "decode-table.inc"

std::int64_t operand_value(std::uint64_t encoded, unsigned bits,
                           const Field &field)
{
    std::uint64_t value = 0;
    for (unsigned position = bits; position != 0; --position) {
        const std::uint64_t bit = std::uint64_t{1} << (position - 1);
        if ((field.mask & bit) != 0) {
            value = (value << 1) | ((encoded & bit) != 0 ? 1 : 0);
        }
    }
    if (field.reverse) {
        std::uint64_t reversed = 0;
        for (unsigned index = 0; index < field.width; ++index) {
            reversed = (reversed << 1) | (value & 1);
            value >>= 1;
        }
        value = reversed;
    }
    std::int64_t result = static_cast<std::int64_t>(value);
    if (field.signed_value
        && (value & (std::uint64_t{1} << (field.width - 1))) != 0) {
        result -= static_cast<std::int64_t>(std::uint64_t{1} << field.width);
    }
    return result * (std::int64_t{1} << field.shift);
}

} // namespace

bool Instruction::has(char letter) const
{
    for (unsigned index = 0; index < operand_count; ++index) {
        if (operands[index].letter == letter) {
            return true;
        }
    }
    return false;
}

std::int64_t Instruction::get(char letter) const
{
    for (unsigned index = 0; index < operand_count; ++index) {
        if (operands[index].letter == letter) {
            return operands[index].value;
        }
    }
    throw std::runtime_error("Operand '" + std::string(1, letter)
                             + "' is absent from " + std::string(name));
}

Instruction decode(std::span<const std::uint8_t> bytes, std::uint32_t pc)
{
    unsigned truncated_length = 0;
    for (const auto &spec : opcode_table) {
        const unsigned available = static_cast<unsigned>(
            std::min<std::size_t>(bytes.size(), spec.length));
        std::uint64_t encoded = 0;
        for (unsigned index = 0; index < available; ++index) {
            encoded = (encoded << 8) | bytes[index];
        }
        const unsigned shift = (spec.length - available) * 8;
        if ((encoded & (spec.mask >> shift)) != (spec.pattern >> shift)) {
            continue;
        }
        if (available != spec.length) {
            if (truncated_length == 0 || spec.length < truncated_length) {
                truncated_length = spec.length;
            }
            continue;
        }
        Instruction instruction{spec.name, spec.execution, spec.format, spec.length};
        for (const auto &field : spec.fields) {
            instruction.operands[instruction.operand_count++] = {
                field.letter, operand_value(encoded, spec.length * 8, field)};
        }
        return instruction;
    }

    std::ostringstream message;
    message << (truncated_length != 0 ? "Truncated" : "Invalid")
            << " BA2 instruction at 0x" << std::hex << std::setw(8)
            << std::setfill('0') << pc;
    if (truncated_length != 0) {
        message << std::dec << ": need " << truncated_length
                << " bytes, have " << bytes.size();
    } else {
        message << ":";
        for (const auto byte : bytes.first(std::min<std::size_t>(bytes.size(), 6))) {
            message << ' ' << std::hex << std::setw(2) << static_cast<unsigned>(byte);
        }
    }
    throw std::runtime_error(message.str());
}

} // namespace ba2
