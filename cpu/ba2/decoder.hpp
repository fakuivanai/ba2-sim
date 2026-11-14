// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef BA2_DECODER_HPP
#define BA2_DECODER_HPP

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace ba2 {

struct Operand {
    char letter;
    std::int64_t value;
};

struct Instruction {
    std::string_view name;
    std::string_view execution;
    std::string_view format;
    unsigned length;
    std::array<Operand, 8> operands{};
    unsigned operand_count = 0;

    bool has(char letter) const;
    std::int64_t get(char letter) const;
};

// Relative operands remain offsets. Other immediates are signed and scaled
// according to the vendor letter table; register operands are register indices.
Instruction decode(std::span<const std::uint8_t> bytes, std::uint32_t pc);

} // namespace ba2

#endif
