"""Inspect static RAM placement in the compiler's big-endian ELF32 output."""
from pathlib import Path
import struct

ELF_HEADER = struct.Struct('>16sHHIIIIIHHHHHH')
SECTION_HEADER = struct.Struct('>IIIIIIIIII')
PROGRAM_HEADER = struct.Struct('>IIIIIIII')
SYMBOL = struct.Struct('>IIIBBH')
RAM_START = 0x04000000
RAM_END = 0x44000000


def inspect_layout(path):
    data = Path(path).read_bytes()
    if data[:6] != b'\x7fELF\x01\x02':
        return None
    header = ELF_HEADER.unpack_from(data)
    if header[1] not in {2, 3}:
        return None
    sections = [
        SECTION_HEADER.unpack_from(data, header[6] + index * header[11])
        for index in range(header[12])
    ]
    names_section = sections[header[13]]
    names = data[names_section[4]:names_section[4] + names_section[5]]

    def string_at(strings, offset):
        end = strings.index(b'\0', offset)
        return strings[offset:end].decode()

    allocated_ram = []
    heap_symbols = {}
    for section in sections:
        name = string_at(names, section[0])
        if section[2] & 2 and section[5] and RAM_START <= section[3] < RAM_END:
            allocated_ram.append({
                'section': name,
                'start': section[3],
                'end': section[3] + section[5],
            })
        if section[1] != 2:
            continue
        strings_section = sections[section[6]]
        strings = data[strings_section[4]:strings_section[4] + strings_section[5]]
        for offset in range(section[4], section[4] + section[5], section[9]):
            symbol = SYMBOL.unpack_from(data, offset)
            name = string_at(strings, symbol[0])
            if name in {'end', '_end'}:
                heap_symbols[name] = symbol[1]
    allocated_segments = []
    for index in range(header[10]):
        segment = PROGRAM_HEADER.unpack_from(data, header[5] + index * header[9])
        if segment[0] == 1 and segment[5] and RAM_START <= segment[2] < RAM_END:
            allocated_segments.append({
                'start': segment[2],
                'end': segment[2] + segment[5],
            })
    static_end = max(
        (item['end'] for item in [*allocated_ram, *allocated_segments]),
        default=RAM_START,
    )
    overlaps = {
        name: value for name, value in heap_symbols.items() if value < static_end
    }
    return {
        'heap_symbols': heap_symbols,
        'allocated_ram_end': static_end,
        'allocated_ram_sections': allocated_ram,
        'allocated_ram_segments': allocated_segments,
        'heap_overlaps_static_ram': bool(overlaps),
        'overlapping_heap_symbols': overlaps,
    }
