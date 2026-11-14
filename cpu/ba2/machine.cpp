/* SPDX-License-Identifier: GPL-3.0-or-later
 * BA2 execution adaptation of OpenRISC integer operations in
 * https://github.com/openrisc/or1ksim/blob/88a125ca5a4c0339ac10f7721c5c86460202324f/cpu/or32/insnset.c
 * Copyright 1999 Damjan Lampret; 2000-2002 Marko Mlinar;
 * 2008 Embecosm Limited; 2009 Jungsook Yang. Original notices remain there.
 * BA register-save operations follow the vendor GCC RTL, with provenance
 * and unresolved hardware assumptions recorded in README.ba2.md.
 */
#include "machine.hpp"
#include <algorithm>
#include <bit>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <sstream>

namespace ba2 {
std::string hex(uint32_t value) {
    std::ostringstream out;
    out << "0x" << std::hex << std::setfill('0') << std::setw(8) << value;
    return out.str();
}

Memory::Memory()
    : regions_{{flash_base, std::vector<uint8_t>(flash_size, 0xff), false, true, "flash"},
               {ram_base, std::vector<uint8_t>(ram_size), true, false, "RAM"}} {
}

const Region &Memory::locate(uint32_t address, uint32_t size) const {
    for (const auto &region : regions_) {
        if (address >= region.base &&
            uint64_t(address) + size <= uint64_t(region.base) + region.data.size()) {
            return region;
        }
    }
    throw Fault("unmapped memory at " + hex(address) + ", size " + std::to_string(size));
}

uint32_t Memory::read(uint32_t address, unsigned width) const {
    if ((width != 1 && width != 2 && width != 4) || address % width != 0) {
        throw Fault("unaligned/invalid read at " + hex(address) + ", width " +
                    std::to_string(width));
    }
    const auto &region = locate(address, width);
    uint32_t value = 0;
    for (unsigned index = 0; index < width; ++index) {
        value = (value << 8) | region.data[address - region.base + index];
    }
    return value;
}

void Memory::write(uint32_t address, unsigned width, uint32_t value) {
    if ((width != 1 && width != 2 && width != 4) || address % width != 0) {
        throw Fault("unaligned/invalid write at " + hex(address) + ", width " +
                    std::to_string(width));
    }
    const auto &found = locate(address, width);
    if (!found.writable) {
        throw Fault("write to code/read-only region at " + hex(address));
    }
    auto &region = const_cast<Region &>(found);
    for (unsigned index = 0; index < width; ++index) {
        region.data[address - region.base + index] =
            static_cast<uint8_t>(value >> (8 * (width - index - 1)));
    }
}

void Memory::load(uint32_t address, std::span<const uint8_t> data) {
    if (data.size() > std::numeric_limits<uint32_t>::max()) {
        throw Fault("oversized image segment");
    }
    auto &region = const_cast<Region &>(locate(address, static_cast<uint32_t>(data.size())));
    std::copy(data.begin(), data.end(), region.data.begin() + (address - region.base));
}

std::span<const uint8_t> Memory::fetch(uint32_t address) const {
    const auto &region = locate(address, 1);
    if (!region.executable) {
        throw Fault("execution outside code at " + hex(address));
    }
    return std::span(region.data).subspan(address - region.base);
}

std::string Memory::dump(uint32_t address, uint32_t size) const {
    const auto &region = locate(address, size);
    std::ostringstream out;
    out << std::hex << std::setfill('0');
    for (uint32_t index = 0; index < size; ++index) {
        out << std::setw(2) << unsigned(region.data[address - region.base + index]);
    }
    return out.str();
}

Machine::Machine() {
    registers[1] = ram_base + ram_size;
}

uint32_t Machine::reg(unsigned number) const {
    if (number > 16) {
        throw Fault("register r" + std::to_string(number) +
                    " is outside the modeled JN51xx GPR/SDK-base register set");
    }
    return number == 0 ? 0 : registers[number];
}

void Machine::set_reg(unsigned number, uint32_t value) {
    // The SDK reserves r16 for its peripheral base, despite the compiler's
    // 16-GPR allocation set. PeripheralRegs_JN516x.h documents 0x02008000;
    // The test machine starts at zero. Pinned SDK register-base contract:
    // https://github.com/devbis/JN-SW-4170/blob/78b9f41cedfdffef188ccc79fb47709274c354e6/Components/HardwareAPI/Include/PeripheralRegs_JN516x.h
    if (number == 0 || number > 16) {
        throw Fault("invalid ordinary write to r" + std::to_string(number));
    }
    if (number == 1 && (value < stack_floor_ || value > ram_base + ram_size || value % 4 != 0)) {
        throw Fault("stack pointer outside/aligned incorrectly for RAM: " + hex(value));
    }
    registers[number] = value;
}

void Machine::load_elf(const std::string &path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        throw Fault("cannot open ELF " + path);
    }
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(stream), {}};
    auto word = [&](size_t at, unsigned width) {
        if (at > bytes.size() || width > bytes.size() - at) {
            throw Fault("truncated ELF");
        }
        uint32_t result = 0;
        for (unsigned i = 0; i < width; ++i) {
            result = (result << 8) | bytes[at + i];
        }
        return result;
    };
    if (bytes.size() < 52 || word(0, 4) != 0x7f454c46 || bytes[4] != 1 || bytes[5] != 2 ||
        bytes[6] != 1) {
        throw Fault("expected a big-endian ELF32 executable");
    }
    if (word(16, 2) != 2 || word(18, 2) != 0x8472) {
        throw Fault("ELF must be an executable for BA32");
    }
    if ((word(36, 4) & 0xf) != 1) {
        throw Fault("ELF architecture flags must select BA2");
    }
    pc = word(24, 4);
    const uint32_t table = word(28, 4);
    const uint32_t width = word(42, 2);
    const uint32_t count = word(44, 2);
    if (width < 32 || uint64_t(table) + uint64_t(width) * count > bytes.size()) {
        throw Fault("invalid ELF program-header table");
    }
    bool loaded = false;
    for (uint32_t i = 0; i < count; ++i) {
        const size_t header = table + size_t(width) * i;
        if (word(header, 4) != 1) {
            continue;
        }
        const uint32_t offset = word(header + 4, 4);
        const uint32_t virtual_address = word(header + 8, 4);
        const uint32_t address = word(header + 12, 4);
        const uint32_t size = word(header + 16, 4);
        const uint32_t memory_size = word(header + 20, 4);
        if (size > memory_size || (size != 0 && uint64_t(offset) + size > bytes.size())) {
            throw Fault("invalid ELF load segment");
        }
        if (size) {
            memory.load(address, std::span(bytes).subspan(offset, size));
        }
        // Bare-metal PT_LOAD uses p_paddr for ROM initializers. RAM begins zeroed;
        // crt0 owns copying initialized data when p_vaddr differs from p_paddr.
        if (memory_size > size && virtual_address >= ram_base &&
            virtual_address < ram_base + ram_size) {
            if (uint64_t(virtual_address) + memory_size > ram_base + ram_size) {
                throw Fault("ELF BSS extends beyond RAM");
            }
            memory.load(virtual_address + size, std::vector<uint8_t>(memory_size - size));
        }
        if (virtual_address >= ram_base &&
            uint64_t(virtual_address) + memory_size <= ram_base + ram_size) {
            stack_floor_ = std::max(stack_floor_, virtual_address + memory_size);
        }
        loaded = true;
    }
    if (!loaded) {
        throw Fault("ELF has no load segments");
    }
    (void)memory.fetch(pc);
}

void Machine::semihost(uint32_t operation) {
    switch (operation) {
    case 0:
        return;
    case 1:
        exit_code = reg(3);
        status = "exit";
        return;
    case 2:
        std::cout << "report(" << hex(reg(3)) << ")\n";
        return;
    case 4:
        std::cout.put(static_cast<char>(reg(3) & 0xff));
        return;
    case 6:
        syscall();
        return;
    default:
        throw Fault("unsupported b.nop semihost operation " + std::to_string(operation));
    }
}

void Machine::syscall() {
    // Vendor newlib/libc/sys/basim/glue.c: r11=call/result, r3-r5=arguments.
    const uint32_t call = reg(11);
    const uint32_t fd = reg(3);
    const uint32_t address = reg(4);
    const uint32_t count = reg(5);
    switch (call) {
    case 1:
        exit_code = reg(3);
        status = "exit";
        return;
    case 4: {
        if ((fd != 1 && fd != 2) || !descriptor_open_[fd]) {
            set_reg(11, uint32_t(-9));
            return;
        }
        auto &out = fd == 1 ? std::cout : std::cerr;
        for (uint32_t i = 0; i < count; ++i) {
            out.put(static_cast<char>(memory.read(address + i, 1)));
        }
        set_reg(11, count);
        return;
    }
    case 3: {
        if (fd != 0 || !descriptor_open_[fd]) {
            set_reg(11, uint32_t(-9));
            return;
        }
        uint32_t copied = 0;
        while (copied < count && input_position_ < input.size()) {
            memory.write(address + copied++, 1, static_cast<uint8_t>(input[input_position_++]));
        }
        set_reg(11, copied);
        return;
    }
    case 6:
        if (fd > 2 || !descriptor_open_[fd]) {
            set_reg(11, uint32_t(-9));
            return;
        }
        descriptor_open_[fd] = false;
        set_reg(11, 0);
        return;
    case 21:
        set_reg(11, fd <= 2 && descriptor_open_[fd] ? 1 : uint32_t(-9));
        return;
    case 22:
        if (fd > 2 || !descriptor_open_[fd]) {
            set_reg(11, uint32_t(-9));
            return;
        }
        // Measured vendor BA32 struct stat: sizeof60, st_mode at4, size at16.
        for (uint32_t i = 0; i < 60; ++i) {
            memory.write(address + i, 1, 0);
        }
        memory.write(address + 4, 4, 0x2000); // newlib S_IFCHR
        set_reg(11, 0);
        return;
    default:
        set_reg(11, uint32_t(-88));
        return; // newlib ENOSYS, no host file access.
    }
}

void Machine::execute(const Instruction &insn) {
    const auto operation = insn.execution;
    const uint32_t current = pc;
    pc += insn.length;
    auto number = [&](char letter) {
        return static_cast<unsigned>(insn.get(letter));
    };
    auto source = [&](char letter) {
        return reg(number(letter));
    };
    auto put = [&](uint32_t value) {
        set_reg(number('D'), value);
    };
    auto literal = [&]() -> uint32_t {
        for (unsigned i = 0; i < insn.operand_count; ++i) {
            const auto operand = insn.operands[i];
            if (std::string_view("ABDQR").find(operand.letter) == std::string_view::npos) {
                return static_cast<uint32_t>(operand.value);
            }
        }
        throw Fault("instruction has no immediate: " + std::string(insn.name));
    };
    auto right = [&]() {
        return insn.has('B') ? source('B') : literal();
    };
    auto signed_word = [](uint32_t value) {
        return std::bit_cast<int32_t>(value);
    };
    auto relation = [&](std::string_view condition, uint32_t a, uint32_t b) {
        if (condition == "eq") {
            return a == b;
        }
        if (condition == "ne") {
            return a != b;
        }
        if (condition == "ges") {
            return signed_word(a) >= signed_word(b);
        }
        if (condition == "gts") {
            return signed_word(a) > signed_word(b);
        }
        if (condition == "les") {
            return signed_word(a) <= signed_word(b);
        }
        if (condition == "lts") {
            return signed_word(a) < signed_word(b);
        }
        if (condition == "geu") {
            return a >= b;
        }
        if (condition == "gtu") {
            return a > b;
        }
        if (condition == "leu") {
            return a <= b;
        }
        if (condition == "ltu") {
            return a < b;
        }
        throw Fault("unknown condition " + std::string(condition));
    };
    auto branch_offset = [&]() {
        return static_cast<uint32_t>(insn.operands[insn.operand_count - 1].value);
    };
    if (operation == "b_movi") {
        if (number('D') == 0) {
            status = "trap";
            error = "b.trap " + std::to_string(static_cast<int32_t>(literal()));
        } else {
            put(literal());
        }
    } else if (operation == "b_mov") {
        if (number('D') == 0) {
            throw Fault("privileged r0 move alias is outside the execution-test model");
        }
        put(source('A'));
    } else if (operation == "bt_add") {
        if (number('D') == 0) {
            semihost(literal());
        } else {
            put(source('D') + (insn.has('A') ? source('A') : literal()));
        }
    } else if (operation == "b_add") {
        put(source('A') + right());
    } else if (operation == "b_sub") {
        put(source('A') - right());
    } else if (operation == "l_and") {
        put(source('A') & right());
    } else if (operation == "l_or") {
        put(source('A') | right());
    } else if (operation == "l_xor") {
        put(source('A') ^ right());
    } else if (operation == "b_nand") {
        put(~(source('A') & right()));
    } else if (operation == "l_mul") {
        put(static_cast<uint32_t>(uint64_t(source('A')) * right()));
    } else if (operation == "l_sll") {
        put(source('A') << (right() & 31));
    } else if (operation == "l_srl") {
        put(source('A') >> (right() & 31));
    } else if (operation == "l_sra") {
        put(static_cast<uint32_t>(signed_word(source('A')) >> (right() & 31)));
    } else if (operation == "l_ror") {
        put(std::rotr(source('A'), static_cast<int>(right() & 31)));
    } else if (operation == "l_cmov") {
        put(flag ? source('A') : source('B'));
    } else if (operation == "b_extbz") {
        put(source('A') & 0xff);
    } else if (operation == "b_extbs") {
        put(static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(source('A')))));
    } else if (operation == "b_exthz") {
        put(source('A') & 0xffff);
    } else if (operation == "b_exths") {
        put(static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(source('A')))));
    } else if (operation == "b_clz") {
        put(static_cast<uint32_t>(std::countl_zero(source('A'))));
    } else if (operation == "l_ff1") {
        put(source('A') == 0 ? 0 : static_cast<uint32_t>(std::countr_zero(source('A')) + 1));
    } else if (operation == "b_swab") {
        const uint32_t value = source('A');
        put((value >> 24) | ((value >> 8) & 0xff00) | ((value << 8) & 0xff0000) | (value << 24));
    } else if (operation == "b_bitrev") {
        uint32_t value = source('A');
        uint32_t result = 0;
        for (unsigned i = 0; i < 32; ++i) {
            result = (result << 1) | (value & 1);
            value >>= 1;
        }
        put(result);
    } else if (operation.starts_with("l_sf")) {
        flag = relation(operation.substr(4), source('A'), right());
    } else if (operation == "b_j" || operation == "b_jal") {
        if (operation == "b_jal") {
            set_reg(9, pc);
        }
        pc = current + branch_offset();
    } else if (operation == "b_return") {
        pc = reg(9);
    } else if (operation == "b_jr" || operation == "b_jalr") {
        const uint32_t target = source('A');
        if (operation == "b_jalr") {
            set_reg(9, pc);
        }
        pc = target;
    } else if (operation == "b_bf" || operation == "b_bnf") {
        if (flag == (operation == "b_bf")) {
            pc = current + branch_offset();
        }
    } else if (operation.starts_with("b_b") && operation != "b_bitrev") {
        const uint32_t a = insn.has('A') ? source('A') : source('B');
        const uint32_t b = insn.has('A') ? source('B') : literal();
        if (relation(operation.substr(3), a, b)) {
            pc = current + branch_offset();
        }
    } else if (operation == "l_entri" || operation == "b_reti" || operation == "l_rtnei") {
        const unsigned count = number('F');
        if (count > 7) {
            throw Fault("entri/reti register range exceeds the JN51xx core");
        }
        const uint32_t size = 4 * (count + static_cast<uint32_t>(insn.get('N')));
        if (operation == "l_entri") {
            const uint32_t old = reg(1);
            if (size > old - stack_floor_) {
                throw Fault("entri frame overflows stack into static RAM");
            }
            for (unsigned i = 0; i < count; ++i) {
                memory.write(old - 4 * (i + 1), 4, reg(9 + i));
            }
            set_reg(1, old - size);
        } else {
            const uint32_t old = reg(1) + size;
            for (unsigned i = 0; i < count; ++i) {
                set_reg(9 + i, memory.read(old - 4 * (i + 1), 4));
            }
            set_reg(1, old);
            if (operation == "b_reti") {
                pc = reg(9);
            }
        }
    } else if (operation == "b_mlwz" || operation == "b_msw") {
        constexpr unsigned counts[] = {2, 3, 4, 8};
        const unsigned count = counts[number('C')];
        const uint32_t address = source('A') + static_cast<uint32_t>(insn.get('K'));
        const unsigned first = number(operation == "b_mlwz" ? 'D' : 'B');
        for (unsigned i = 0; i < count; ++i) {
            if (operation == "b_mlwz") {
                set_reg(first + i, memory.read(address + 4 * i, 4));
            } else {
                memory.write(address + 4 * i, 4, reg(first + i));
            }
        }
    } else if (operation == "l_lbz" || operation == "l_lhz" || operation == "l_lwz" ||
               operation == "b_lws") {
        const unsigned width = operation == "l_lbz" ? 1 : operation == "l_lhz" ? 2 : 4;
        put(memory.read(source('A') + literal(), width));
    } else if (operation == "l_sb" || operation == "l_sh" || operation == "l_sw") {
        const unsigned width = operation == "l_sb" ? 1 : operation == "l_sh" ? 2 : 4;
        memory.write(source('A') + literal(), width, source('B'));
    } else {
        throw Fault("unsupported JN51xx execution operation " + std::string(insn.name) + " / " +
                    std::string(operation));
    }
}

void Machine::step() {
    if (status != "running") {
        throw Fault("cannot step a stopped machine");
    }
    const uint32_t instruction_pc = pc;
    try {
        // This compiler-test machine executes immutable flash code only.
        Instruction instruction;
        if (pc >= flash_base && pc < flash_base + flash_size) {
            auto found = decoded_.find(pc);
            if (found == decoded_.end()) {
                found = decoded_.emplace(pc, decode(memory.fetch(pc), pc)).first;
            }
            instruction = found->second;
        } else {
            instruction = decode(memory.fetch(pc), pc);
        }
        if (trace) {
            *trace << hex(pc) << ' ' << instruction.name << '\n';
        }
        ++coverage[std::string(instruction.name)];
        ++steps;
        execute(instruction);
    } catch (const std::exception &exception) {
        pc = instruction_pc;
        status = "fault";
        error = std::string(exception.what()) + " at PC " + hex(pc);
    }
}

void Machine::run(uint64_t limit, bool single_step) {
    while (status == "running" && steps < limit) {
        step();
    }
    if (status == "running") {
        status = single_step ? "step" : "limit";
        if (!single_step) {
            error = "instruction limit reached";
        }
    }
}
} // namespace ba2
