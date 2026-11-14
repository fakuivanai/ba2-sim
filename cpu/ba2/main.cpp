// SPDX-License-Identifier: GPL-3.0-or-later
#include "build-id.hpp"
#include "machine.hpp"
#include <charconv>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <sstream>
#include <utility>

namespace {
uint64_t number(const std::string &text) {
    size_t used = 0;
    const auto result = std::stoull(text, &used, 0);
    if (used != text.size() || text.starts_with('-')) {
        throw std::runtime_error("invalid number " + text);
    }
    return result;
}

uint32_t word(const std::string &text) {
    const auto value = number(text);
    if (value > std::numeric_limits<uint32_t>::max()) {
        throw std::runtime_error("value exceeds 32 bits: " + text);
    }
    return static_cast<uint32_t>(value);
}

std::pair<std::string, std::string> split(const std::string &text, char delimiter) {
    const auto at = text.find(delimiter);
    if (at == std::string::npos) {
        throw std::runtime_error("expected separated argument: " + text);
    }
    return {text.substr(0, at), text.substr(at + 1)};
}

std::vector<uint8_t> bytes(const std::string &text) {
    if (text.empty() || text.size() % 2 != 0) {
        throw std::runtime_error("expected nonempty hexadecimal bytes");
    }
    std::vector<uint8_t> result;
    for (size_t i = 0; i < text.size(); i += 2) {
        unsigned value = 0;
        const auto parsed = std::from_chars(text.data() + i, text.data() + i + 2, value, 16);
        if (parsed.ec != std::errc{} || parsed.ptr != text.data() + i + 2) {
            throw std::runtime_error("invalid hexadecimal bytes");
        }
        result.push_back(static_cast<uint8_t>(value));
    }
    return result;
}

std::string quote(const std::string &text) {
    std::ostringstream out;
    out << '"';
    for (const unsigned char c : text) {
        switch (c) {
        case '\\':
            out << "\\\\";
            break;
        case '"':
            out << "\\\"";
            break;
        case '\n':
            out << "\\n";
            break;
        case '\r':
            out << "\\r";
            break;
        case '\t':
            out << "\\t";
            break;
        default:
            if (c < 32) {
                out << "\\u00" << "0123456789abcdef"[c >> 4] << "0123456789abcdef"[c & 15];
            } else {
                out << static_cast<char>(c);
            }
        }
    }
    out << '"';
    return out.str();
}

void write_result(std::ostream &out, const ba2::Machine &machine,
                  const std::vector<std::pair<uint32_t, uint32_t>> &dumps) {
    out << "{\n  \"source_build_id\": " << quote(BA2_SOURCE_BUILD_ID)
        << ",\n  \"profile\": " << quote(machine.memory.layout().name)
        << ",\n  \"status\": " << quote(machine.status)
        << ",\n  \"error\": " << quote(machine.error) << ",\n  \"pc\": " << machine.pc
        << ",\n  \"exit_code\": " << machine.exit_code << ",\n  \"steps\": " << machine.steps
        << ",\n  \"flag\": " << (machine.flag ? "true" : "false") << ",\n  \"registers\": [";
    for (size_t i = 0; i < machine.registers.size(); ++i) {
        out << (i ? ", " : "");
        if (machine.register_known(static_cast<unsigned>(i))) {
            out << machine.registers[i];
        } else {
            out << "null";
        }
    }
    out << "],\n  \"coverage\": {";
    bool first = true;
    for (const auto &[name, count] : machine.coverage) {
        out << (first ? "" : ",") << "\n    " << quote(name) << ": " << count;
        first = false;
    }
    out << "\n  },\n  \"memory\": {";
    first = true;
    for (const auto &[address, size] : dumps) {
        out << (first ? "" : ",") << "\n    " << quote(ba2::hex(address)) << ": "
            << quote(machine.memory.dump(address, size));
        first = false;
    }
    out << "\n  }\n}\n";
}
} // namespace

int main(int argc, char **argv) {
    ba2::MemoryProfile profile = ba2::MemoryProfile::chip;
    for (int index = 1; index + 1 < argc; ++index) {
        if (std::string_view(argv[index]) == "--profile") {
            profile = std::string_view(argv[index + 1]) == "compiler" ? ba2::MemoryProfile::compiler
                                                                      : ba2::MemoryProfile::chip;
        }
    }
    ba2::Machine machine(profile);
    std::string elf;
    std::string raw;
    std::string result_path;
    std::string trace_path;
    std::string input_path;
    uint64_t limit = 10000000;
    bool stepping = false;
    std::optional<uint32_t> entry;
    std::vector<std::pair<unsigned, uint32_t>> registers;
    std::vector<std::pair<uint32_t, std::vector<uint8_t>>> initial_memory;
    std::vector<std::pair<uint32_t, uint32_t>> dumps;
    try {
        for (int i = 1; i < argc; ++i) {
            const std::string option = argv[i];
            auto argument = [&]() -> std::string {
                if (++i >= argc) {
                    throw std::runtime_error("missing argument after " + option);
                }
                return argv[i];
            };
            if (option == "--profile") {
                const std::string selected = argument();
                if (selected != "chip" && selected != "compiler") {
                    throw std::runtime_error("unknown memory profile " + selected);
                }
            } else if (option == "--max-steps") {
                limit = number(argument());
            } else if (option == "--steps") {
                limit = number(argument());
                stepping = true;
            } else if (option == "--pc") {
                entry = word(argument());
            } else if (option == "--code") {
                raw = argument();
            } else if (option == "--result") {
                result_path = argument();
            } else if (option == "--trace") {
                trace_path = argument();
            } else if (option == "--input") {
                input_path = argument();
            } else if (option == "--register") {
                auto [name, value] = split(argument(), '=');
                if (name.starts_with('r')) {
                    name.erase(0, 1);
                }
                registers.emplace_back(word(name), word(value));
            } else if (option == "--load") {
                const auto [address, data] = split(argument(), ':');
                initial_memory.emplace_back(word(address), bytes(data));
            } else if (option == "--dump") {
                const auto [address, size] = split(argument(), ':');
                dumps.emplace_back(word(address), word(size));
            } else if (option == "--help") {
                std::cout << "usage: ba2-sim [--profile chip|compiler] [--max-steps N] [--result "
                             "JSON] [--trace FILE] ELF\n"
                             "       ba2-sim --code HEX [--pc ADDRESS] [--register R=VALUE] "
                             "[--load ADDRESS:HEX]\n"
                             "               [--dump ADDRESS:SIZE] --steps N [--result JSON]\n";
                return 0;
            } else if (option.starts_with('-') || !elf.empty()) {
                throw std::runtime_error("unexpected argument " + option);
            } else {
                elf = option;
            }
        }
        if (elf.empty() == raw.empty()) {
            throw std::runtime_error("supply exactly one ELF or --code");
        }
        if (!elf.empty()) {
            machine.load_elf(elf);
        }
        if (entry) {
            machine.pc = *entry;
        }
        if (!raw.empty()) {
            machine.memory.load(machine.pc, bytes(raw));
        }
        for (const auto &[address, data] : initial_memory) {
            machine.memory.load(address, data);
        }
        for (const auto &[index, value] : registers) {
            machine.set_reg(index, value);
        }
        if (!input_path.empty()) {
            std::ifstream stream(input_path, std::ios::binary);
            if (!stream) {
                throw std::runtime_error("cannot open input file");
            }
            machine.input = std::string{std::istreambuf_iterator<char>(stream), {}};
        }
        std::ofstream trace;
        if (!trace_path.empty()) {
            trace.open(trace_path);
            if (!trace) {
                throw std::runtime_error("cannot open trace file");
            }
            machine.trace = &trace;
        }
        machine.run(limit, stepping);
    } catch (const std::exception &exception) {
        machine.status = "fault";
        machine.error = exception.what();
    }
    try {
        if (result_path.empty()) {
            write_result(std::cout, machine, dumps);
        } else {
            std::ofstream result(result_path);
            if (!result) {
                throw std::runtime_error("cannot open result file");
            }
            write_result(result, machine, dumps);
        }
    } catch (const std::exception &exception) {
        std::cerr << exception.what() << '\n';
        return 125;
    }
    if (machine.status == "exit") {
        return static_cast<int>(machine.exit_code & 255);
    }
    if (machine.status == "step") {
        return 0;
    }
    std::cerr << machine.status << ": " << machine.error << '\n';
    if (machine.status == "limit") {
        return 124;
    }
    if (machine.status == "trap") {
        return 126;
    }
    return 125;
}
