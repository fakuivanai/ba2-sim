// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "decoder.hpp"
#include <array>
#include <cstdint>
#include <map>
#include <ostream>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace ba2 {
constexpr uint32_t flash_base = 0x00080000;
constexpr uint32_t flash_size = 0x00080000;
constexpr uint32_t ram_base = 0x04000000;
constexpr uint32_t ram_size = 0x00008000;

struct Fault : std::runtime_error {
    using std::runtime_error::runtime_error;
};

struct Region {
    uint32_t base;
    std::vector<uint8_t> data;
    bool writable;
    bool executable;
    std::string name;
};

class Memory {
  public:
    Memory();
    uint32_t read(uint32_t address, unsigned width) const;
    void write(uint32_t address, unsigned width, uint32_t value);
    void load(uint32_t address, std::span<const uint8_t> data);
    std::span<const uint8_t> fetch(uint32_t address) const;
    std::string dump(uint32_t address, uint32_t size) const;

  private:
    std::vector<Region> regions_;
    const Region &locate(uint32_t address, uint32_t size) const;
};

class Machine {
  public:
    Memory memory;
    std::array<uint32_t, 32> registers{};
    uint32_t pc = flash_base;
    bool flag = false;
    uint64_t steps = 0;
    std::string status = "running";
    std::string error;
    uint32_t exit_code = 0;
    std::map<std::string, uint64_t> coverage;
    std::ostream *trace = nullptr;
    std::string input;
    Machine();
    void load_elf(const std::string &path);
    void step();
    void run(uint64_t limit, bool single_step = false);
    uint32_t reg(unsigned number) const;
    void set_reg(unsigned number, uint32_t value);

  private:
    std::map<uint32_t, Instruction> decoded_;
    size_t input_position_ = 0;
    std::array<bool, 3> descriptor_open_{true, true, true};
    uint32_t stack_floor_ = ram_base;
    void semihost(uint32_t operation);
    void syscall();
    void execute(const Instruction &instruction);
};

std::string hex(uint32_t value);
} // namespace ba2
