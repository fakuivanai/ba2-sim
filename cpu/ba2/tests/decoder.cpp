// SPDX-License-Identifier: GPL-3.0-or-later
#include "decoder.hpp"

#include <array>
#include <initializer_list>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

// The vendor assembler/linker produced these bytes from decoder_fixture.S.
// binutils-2.22-ba-r33675.tar.xz at:
// https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/binutils-2.22-ba-r33675.tar.xz
// The test does not use the decoder's encoder or table generator to construct
// its expected operands. The fixture includes all four instruction lengths.
constexpr std::array<std::uint8_t, 51> encoded = {
    0x01, 0xe9, 0x00, 0x56, 0x04, 0x64, 0x08, 0xa6,
    0x0c, 0x7f, 0x33, 0xf0, 0x01, 0x2d, 0xaf, 0x3f,
    0x29, 0x07, 0xff, 0xcd, 0xe7, 0x6f, 0xff, 0x90,
    0xe0, 0xf7, 0xb3, 0xd5, 0x91, 0x3c, 0x85, 0x9f,
    0xd1, 0xbe, 0xc0, 0x7f, 0xa4, 0x00, 0x3b, 0xff,
    0xff, 0xff, 0x51, 0x21, 0xdf, 0x00, 0x00, 0x00,
    0x10, 0x04, 0x00,
};

void require(bool condition, const std::string &message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template<class Function>
void requires_error(Function function, std::string_view fragment)
{
    try {
        function();
    } catch (const std::runtime_error &error) {
        require(std::string_view(error.what()).find(fragment) != std::string_view::npos,
                std::string("Unexpected error: ") + error.what());
        return;
    }
    throw std::runtime_error("Expected an error containing " + std::string(fragment));
}

} // namespace

int main()
{
    unsigned offset = 0;
    auto check = [&](std::string_view name, std::string_view execution,
                     unsigned length, std::initializer_list<ba2::Operand> operands) {
        const auto instruction = ba2::decode(std::span{encoded}.subspan(offset), offset);
        require(instruction.name == name, "Wrong instruction at " + std::to_string(offset));
        require(instruction.execution == execution, "Wrong execution handler");
        require(instruction.length == length, "Wrong instruction length");
        require(instruction.operand_count == operands.size(), "Wrong operand count");
        for (const auto expected : operands) {
            require(instruction.has(expected.letter), "Missing operand");
            require(instruction.get(expected.letter) == expected.value, "Wrong operand value");
        }
        require(!instruction.has('?'), "Unknown operand was present");
        requires_error(
            [&] {
                instruction.get('?');
            },
            std::string(name));
        offset += length;
    };
    check("bt.movi", "b_movi", 2, {{'D', 15}, {'G', -7}});
    check("bt.addi", "bt_add", 2, {{'D', 2}, {'G', 6}});
    check("bt.mov", "b_mov", 2, {{'D', 3}, {'A', 4}});
    check("bt.add", "bt_add", 2, {{'D', 5}, {'A', 6}});
    check("bt.j", "b_j", 2, {{'T', -8}});
    check("bn.addi", "b_add", 3, {{'D', 31}, {'A', 16}, {'O', -128}});
    check("bn.sw", "l_sw", 3, {{'K', 252}, {'A', 15}, {'B', 13}});
    check("bn.lhz", "l_lhz", 3, {{'D', 8}, {'M', 254}, {'A', 7}});
    check("bg.lwz", "l_lwz", 4, {{'D', 15}, {'W', -12}, {'A', 7}});
    check("bw.addi", "b_add", 6, {{'D', 7}, {'A', 0}, {'g', -1985229329}});
    check("bn.sfgtsi", "l_sfgts", 3, {{'A', 5}, {'O', -7}});
    check("bg.bgeui", "b_bgeu", 4, {{'B', 12}, {'I', -1}, {'U', -32}});
    check("bw.jal", "b_jal", 6, {{'z', -36}});
    check("bn.mlwz", "b_mlwz", 3, {{'D', 9}, {'K', 248}, {'A', 1}, {'C', 3}});
    check("bt.movi", "b_movi", 2, {{'D', 0}, {'G', 0}});
    check("bt.addi", "bt_add", 2, {{'D', 0}, {'G', 0}});
    check("bt.mov", "b_mov", 2, {{'D', 0}, {'A', 0}});
    require(offset == encoded.size(), "Did not consume the whole vendor fixture");

    requires_error(
        [] {
            ba2::decode({}, 0x12345678);
        },
        "Truncated BA2 instruction at 0x12345678");
    const std::array<std::uint8_t, 1> invalid = {0x10};
    requires_error(
        [&] {
            ba2::decode(invalid, 0xabcdef00);
        },
        "Invalid BA2 instruction at 0xabcdef00");
    const std::array<std::uint8_t, 2> truncated = {0x90, 0xe0};
    requires_error(
        [&] {
            ba2::decode(truncated, 0x100);
        },
        "need 6 bytes, have 2");
    const std::array<std::uint8_t, 3> return_with_ignored_bits = {0x47, 0xdc, 0xff};
    const auto returned = ba2::decode(return_with_ignored_bits, 0);
    require(returned.name == "bn.return" && returned.operand_count == 0,
            "Ignored encoding bits or operand-free instruction failed");
    std::cout << "Vendor assembler decoder fixture and error checks passed\n";
}
