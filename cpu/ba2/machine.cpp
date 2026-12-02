/* SPDX-License-Identifier: GPL-3.0-or-later
 * BA2 execution adaptation of OpenRISC integer operations in
 * https://github.com/openrisc/or1ksim/blob/88a125ca5a4c0339ac10f7721c5c86460202324f/cpu/or32/insnset.c
 * Copyright 1999 Damjan Lampret; 2000-2002 Marko Mlinar;
 * 2008 Embecosm Limited; 2009 Jungsook Yang; contributors Jeremy Bennett and Julius Baxter.
 * Original notices remain there. BA register-save operations follow the vendor GCC RTL, with provenance
 * and unresolved hardware assumptions recorded in QUALIFICATION.md.
 */
#include "machine.hpp"
#include <algorithm>
#include <bit>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <sstream>
#include <sys/mman.h>
#include <unistd.h>

namespace ba2 {
std::string hex(uint32_t value) {
    std::ostringstream out;
    out << "0x" << std::hex << std::setfill('0') << std::setw(8) << value;
    return out.str();
}

MemoryLayout memory_layout(MemoryProfile profile) {
    switch (profile) {
    case MemoryProfile::chip:
        return {"chip", flash_base, flash_size, ram_base, ram_size};
    case MemoryProfile::compiler:
        return {"compiler", flash_base, 0x00800000, ram_base, 0x40000000};
    }
    throw Fault("unknown memory profile");
}

void MappingDeleter::operator()(uint8_t *pointer) const noexcept {
    if (pointer != nullptr) {
        munmap(pointer, size);
    }
}

Region::Region(uint32_t address, uint32_t length, bool write, bool execute, std::string label)
    : base(address), size(length), data(nullptr, MappingDeleter{length}), writable(write),
      executable(execute), name(std::move(label)) {
    void *mapping =
        mmap(nullptr, length, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mapping == MAP_FAILED) {
        throw Fault("cannot allocate the " + name + " memory mapping");
    }
    data.reset(static_cast<uint8_t *>(mapping));
    if (executable) {
        std::memset(data.get(), 0xff, length);
    }
}

Memory::Memory(MemoryProfile profile) : layout_(memory_layout(profile)) {
    regions_.reserve(2);
    regions_.emplace_back(layout_.code_base, layout_.code_size, false, true, "flash");
    regions_.emplace_back(layout_.data_base, layout_.data_size, true, false, "RAM");
}

const MemoryLayout &Memory::layout() const {
    return layout_;
}

void Memory::check_range(uint32_t address, uint32_t size) const {
    (void)locate(address, size);
}

void Memory::check_write_range(uint32_t address, uint32_t size) const {
    if (!locate(address, size).writable) {
        throw Fault("write to code/read-only region at " + hex(address));
    }
}

const Region &Memory::locate(uint32_t address, uint32_t size) const {
    for (const auto &region : regions_) {
        if (address >= region.base &&
            uint64_t(address) + size <= uint64_t(region.base) + region.size) {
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
        value = (value << 8) | region.data.get()[address - region.base + index];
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
        region.data.get()[address - region.base + index] =
            static_cast<uint8_t>(value >> (8 * (width - index - 1)));
    }
}

void Memory::load(uint32_t address, std::span<const uint8_t> data) {
    if (data.size() > std::numeric_limits<uint32_t>::max()) {
        throw Fault("oversized image segment");
    }
    auto &region = const_cast<Region &>(locate(address, static_cast<uint32_t>(data.size())));
    std::copy(data.begin(), data.end(), region.data.get() + (address - region.base));
}

void Memory::zero(uint32_t address, uint32_t size) {
    const auto &region = locate(address, size);
    uint8_t *begin = region.data.get() + (address - region.base);
    // Anonymous RAM pages start zeroed. Discard complete BSS pages instead of
    // materializing a potentially huge stress-test allocation on the host.
    const size_t page = static_cast<size_t>(sysconf(_SC_PAGESIZE));
    const uintptr_t first = reinterpret_cast<uintptr_t>(begin);
    const uintptr_t end = first + size;
    const uintptr_t aligned_first = (first + page - 1) & ~(page - 1);
    const uintptr_t aligned_end = end & ~(page - 1);
    if (aligned_first < aligned_end) {
        std::memset(begin, 0, aligned_first - first);
        void *middle = reinterpret_cast<void *>(aligned_first);
        if (madvise(middle, aligned_end - aligned_first, MADV_DONTNEED) != 0) {
            std::memset(middle, 0, aligned_end - aligned_first);
        }
        std::memset(reinterpret_cast<void *>(aligned_end), 0, end - aligned_end);
    } else {
        std::memset(begin, 0, size);
    }
}

std::span<const uint8_t> Memory::fetch(uint32_t address) const {
    const auto &region = locate(address, 1);
    const bool stack_execution =
        stack_code_.has_value() && address >= stack_code_->first &&
        uint64_t(address) < uint64_t(stack_code_->first) + stack_code_->second;
    if (!region.executable && !stack_execution) {
        throw Fault("execution outside code at " + hex(address));
    }
    return std::span<const uint8_t>(region.data.get(), region.size).subspan(address - region.base);
}

void Memory::set_stack_code(uint32_t address, uint32_t size) {
    const auto &region = locate(address, size);
    if (!region.writable) {
        throw Fault("compiler trampoline range must be in writable RAM");
    }
    stack_code_ = {address, size};
}

std::string Memory::dump(uint32_t address, uint32_t size) const {
    const auto &region = locate(address, size);
    std::ostringstream out;
    out << std::hex << std::setfill('0');
    for (uint32_t index = 0; index < size; ++index) {
        out << std::setw(2) << unsigned(region.data.get()[address - region.base + index]);
    }
    return out.str();
}

Machine::Machine(MemoryProfile profile) : memory(profile) {
    registers[1] = memory.layout().data_base + memory.layout().data_size;
    stack_floor_ = memory.layout().data_base;
    if (profile == MemoryProfile::compiler) {
        const uint32_t base = memory.layout().data_base + memory.layout().data_size / 2;
        memory.set_stack_code(base, memory.layout().data_size / 2);
    }
}

uint32_t Machine::reg(unsigned number) const {
    if (number > 16) {
        throw Fault("register r" + std::to_string(number) +
                    " is outside the modeled JN51xx GPR/SDK-base register set");
    }
    if (!register_known(number)) {
        throw Fault("read of indeterminate r" + std::to_string(number) +
                    " after successful cmpxchg; success destination semantics are unqualified");
    }
    return number == 0 ? 0 : registers[number];
}

bool Machine::register_known(unsigned number) const {
    return !unknown_registers_.at(number);
}

void Machine::set_reg(unsigned number, uint32_t value) {
    // The SDK reserves r16 for its peripheral base, despite the compiler's
    // 16-GPR allocation set. PeripheralRegs_JN516x.h documents 0x02008000;
    // The test machine starts at zero. Pinned SDK register-base contract:
    // https://github.com/devbis/JN-SW-4170/blob/78b9f41cedfdffef188ccc79fb47709274c354e6/Components/HardwareAPI/Include/PeripheralRegs_JN516x.h
    if (number == 0 || number > 16) {
        throw Fault("invalid ordinary write to r" + std::to_string(number));
    }
    const auto &layout = memory.layout();
    if (number == 1 &&
        (value < stack_floor_ || value > layout.data_base + layout.data_size || value % 4 != 0)) {
        throw Fault("stack pointer outside/aligned incorrectly for RAM: " + hex(value));
    }
    registers[number] = value;
    unknown_registers_[number] = false;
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
        if (memory_size == 0) {
            continue;
        }
        const auto &layout = memory.layout();
        if (virtual_address >= layout.data_base &&
            virtual_address < layout.data_base + layout.data_size &&
            uint64_t(virtual_address) + memory_size > layout.data_base + layout.data_size) {
            throw Fault("ELF BSS extends beyond RAM");
        }
        memory.check_range(virtual_address, memory_size);
        if (size) {
            memory.load(address, std::span(bytes).subspan(offset, size));
        }
        // Bare-metal PT_LOAD uses p_paddr for ROM initializers. RAM begins zeroed;
        // crt0 owns copying initialized data when p_vaddr differs from p_paddr.
        if (memory_size > size) {
            memory.zero(virtual_address + size, memory_size - size);
        }
        if (virtual_address >= layout.data_base &&
            uint64_t(virtual_address) + memory_size <= layout.data_base + layout.data_size) {
            stack_floor_ = std::max(stack_floor_, virtual_address + memory_size);
        }
        loaded = true;
    }
    if (!loaded) {
        throw Fault("ELF has no load segments");
    }
    // Vendor newlib's absolute heap-limit symbol partitions heap and stack.
    // Honor it for stack checks instead of allowing stack frames to overwrite
    // the allocator's entire declared heap. Stripped/raw ELFs retain the
    // conservative static-RAM floor derived from PT_LOAD.
    const uint32_t sections = word(32, 4);
    const uint32_t section_width = word(46, 2);
    const uint32_t section_count = word(48, 2);
    if (section_count != 0) {
        if (section_width < 40 ||
            uint64_t(sections) + uint64_t(section_width) * section_count > bytes.size()) {
            throw Fault("invalid ELF section-header table");
        }
        for (uint32_t index = 0; index < section_count; ++index) {
            const size_t header = sections + size_t(section_width) * index;
            if (word(header + 4, 4) != 2) {
                continue;
            }
            const uint32_t offset = word(header + 16, 4);
            const uint32_t size = word(header + 20, 4);
            const uint32_t strings_index = word(header + 24, 4);
            const uint32_t symbol_width = word(header + 36, 4);
            if (symbol_width < 16 || size % symbol_width != 0 ||
                uint64_t(offset) + size > bytes.size() || strings_index >= section_count) {
                throw Fault("invalid ELF symbol table");
            }
            const size_t strings_header = sections + size_t(section_width) * strings_index;
            const uint32_t strings_offset = word(strings_header + 16, 4);
            const uint32_t strings_size = word(strings_header + 20, 4);
            if (uint64_t(strings_offset) + strings_size > bytes.size()) {
                throw Fault("invalid ELF symbol strings");
            }
            for (uint32_t at = 0; at < size; at += symbol_width) {
                const uint32_t name_offset = word(offset + at, 4);
                if (name_offset >= strings_size) {
                    throw Fault("invalid ELF symbol name");
                }
                const auto first = bytes.begin() + strings_offset + name_offset;
                const auto end = bytes.begin() + strings_offset + strings_size;
                const auto last = std::find(first, end, uint8_t{0});
                if (last == end) {
                    throw Fault("unterminated ELF symbol name");
                }
                const std::string name(first, last);
                if (name == "_heap_limit" && word(offset + at + 14, 2) != 0) {
                    const uint32_t limit = word(offset + at + 4, 4);
                    const auto &layout = memory.layout();
                    if (limit < layout.data_base || limit > layout.data_base + layout.data_size) {
                        throw Fault("ELF heap limit lies outside RAM");
                    }
                    stack_floor_ = std::max(stack_floor_, limit);
                }
            }
        }
    }
    if (std::string_view(memory.layout().name) == "compiler") {
        const uint32_t end = memory.layout().data_base + memory.layout().data_size;
        memory.set_stack_code(stack_floor_, end - stack_floor_);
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
    switch (call) {
    case 1:
        exit_code = reg(3);
        status = "exit";
        return;
    case 4: {
        const uint32_t fd = reg(3);
        if ((fd != 1 && fd != 2) || !descriptor_open_[fd]) {
            set_reg(11, uint32_t(-9));
            return;
        }
        const uint32_t address = reg(4);
        const uint32_t count = reg(5);
        auto &out = fd == 1 ? std::cout : std::cerr;
        for (uint32_t i = 0; i < count; ++i) {
            out.put(static_cast<char>(memory.read(address + i, 1)));
        }
        set_reg(11, count);
        return;
    }
    case 3: {
        const uint32_t fd = reg(3);
        if (fd != 0 || !descriptor_open_[fd]) {
            set_reg(11, uint32_t(-9));
            return;
        }
        const uint32_t address = reg(4);
        const uint32_t count = reg(5);
        uint32_t copied = 0;
        while (copied < count && input_position_ < input.size()) {
            memory.write(address + copied++, 1, static_cast<uint8_t>(input[input_position_++]));
        }
        set_reg(11, copied);
        return;
    }
    case 6: {
        const uint32_t fd = reg(3);
        if (fd > 2 || !descriptor_open_[fd]) {
            set_reg(11, uint32_t(-9));
            return;
        }
        descriptor_open_[fd] = false;
        set_reg(11, 0);
        return;
    }
    case 21: {
        const uint32_t fd = reg(3);
        set_reg(11, fd <= 2 && descriptor_open_[fd] ? 1 : uint32_t(-9));
        return;
    }
    case 22: {
        const uint32_t fd = reg(3);
        if (fd > 2 || !descriptor_open_[fd]) {
            set_reg(11, uint32_t(-9));
            return;
        }
        const uint32_t address = reg(4);
        // Measured vendor BA32 struct stat: sizeof60, st_mode at4, size at16.
        for (uint32_t i = 0; i < 60; ++i) {
            memory.write(address + i, 1, 0);
        }
        memory.write(address + 4, 4, 0x2000); // newlib S_IFCHR
        set_reg(11, 0);
        return;
    }
    default:
        set_reg(11, uint32_t(-88));
        return; // newlib ENOSYS, no host file access.
    }
}

void Machine::execute(const Instruction &insn) {
    const auto operation = insn.execution;
    // Optional atomic contracts are qualified only for the compiler test profile.
    // Chip rejection is a device-specific qualification policy.
    if ((operation == "b_aadd" || operation == "b_cmpxchg") &&
        std::string_view(memory.layout().name) != "compiler") {
        throw Fault(std::string(insn.name) + " is not qualified for chip profile");
    }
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
    } else if (operation == "b_aadd") {
        // Vendor ba-sync.md sync_new_addsi returns and stores the new value.
        // Its RTL preserves the comparison flag. Provenance is below.
        const uint32_t addend = source('A');
        const uint32_t address = source('B');
        const uint32_t value = memory.read(address, 4) + addend;
        memory.check_write_range(address, 4);
        put(value);
        memory.write(address, 4, value);
    } else if (operation == "b_cmpxchg") {
        // Compiler-visible contract inferred from vendor gcc/config/ba/ba-sync.md:
        // https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/gcc-4.7.4-ba-r36379.tar.xz
        // The emitter only consumes D on failure. Do not invent its success value.
        const uint32_t expected = source('D');
        const uint32_t address = source('B');
        const uint32_t observed = memory.read(address, 4);
        memory.check_write_range(address, 4);
        const uint32_t replacement = observed == expected ? source('A') : 0;
        put(observed);
        if (observed == expected) {
            memory.write(address, 4, replacement);
            unknown_registers_[number('D')] = true;
        }
        flag = observed != expected;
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
    } else if (operation == "b_ja") {
        // The vendor trampoline template patches this non-relative immediate
        // with the nested function's address; r9 remains the caller's link.
        pc = literal();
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
        // Cache immutable flash only. Stack trampolines are decoded on each fetch.
        Instruction instruction;
        const auto &layout = memory.layout();
        if (pc >= layout.code_base && pc < layout.code_base + layout.code_size) {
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
