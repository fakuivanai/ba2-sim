# SPDX-License-Identifier: GPL-3.0-or-later
"""Independent mathematical expectations and deterministic BA2 case recipes.

Arithmetic uses Python integers reduced modulo 2**32, not the simulator's C++
operations. Instruction meanings and save layouts follow the pinned vendor GCC
RTL/GDB evidence recorded in tests/ba2/instructions.json. Policy-only cases
are labelled. Neither this oracle nor paired compiler runs are silicon proof.
"""
import copy
import hashlib
import random
import struct

from catalogue import boundary_immediates, catalogue, render

BASE = 0x00080000
RAM = 0x04000000
TOP = 0x04008000
MASK = 0xffffffff
WORDS = (
    0, 1, 2, 3, 7, 8, 15, 16, 31, 32, 63, 64, 127, 128,
    255, 256, 32767, 32768, 65535, 65536, 0x7fffffff,
    0x80000000, 0xfffffffe, 0xffffffff, 0x55555555, 0xaaaaaaaa,
    0x01234567, 0x89abcdef,
)
PAIRS = (
    (0, 0), (MASK, 1), (0x7fffffff, 1), (0x80000000, MASK),
    (0x80000000, 0x80000000), (MASK, MASK), (0, MASK),
    (0xaaaaaaaa, 0x55555555), (0x89abcdef, 0x01234567),
    (0xffff, 0xffff), (1, 31), (1, 0),
)
REGISTERS = (
    {'D': 3, 'A': 4, 'B': 5},
    {'D': 4, 'A': 4, 'B': 5},
    {'D': 5, 'A': 4, 'B': 5},
    {'D': 16, 'A': 2, 'B': 15},
    {'D': 15, 'A': 16, 'B': 2},
    {'D': 8, 'A': 9, 'B': 10},
)
BINARY = {
    'b_add': 'add', 'bt_add': 'add', 'b_sub': 'sub',
    'l_and': 'and', 'l_or': 'or', 'l_xor': 'xor',
    'b_nand': 'nand', 'l_mul': 'mul',
}
UNARY = {
    'b_movi': 'movi', 'b_mov': 'mov', 'b_extbz': 'extbz',
    'b_extbs': 'extbs', 'b_exthz': 'exthz', 'b_exths': 'exths',
    'b_clz': 'clz', 'l_ff1': 'ff1', 'b_swab': 'swab',
    'b_bitrev': 'bitrev', 'l_cmov': 'cmov',
}
SHIFTS = {'l_sll': 'sll', 'l_srl': 'srl', 'l_sra': 'sra', 'l_ror': 'ror'}
MEMORY = {
    'l_lbz': ('load', 1), 'l_lhz': ('load', 2),
    'l_lwz': ('load', 4), 'b_lws': ('load', 4),
    'l_sb': ('store', 1), 'l_sh': ('store', 2), 'l_sw': ('store', 4),
}


def word(value):
    return value & MASK


def signed(value, bits=32):
    value &= (1 << bits) - 1
    return value - (1 << bits) if value & (1 << (bits - 1)) else value


def binary(operation, left, right):
    if operation == 'add':
        value = left + right
    elif operation == 'sub':
        value = left - right
    elif operation == 'and':
        value = left & right
    elif operation == 'or':
        value = left | right
    elif operation == 'xor':
        value = left ^ right
    elif operation == 'nand':
        value = ~(left & right)
    elif operation == 'mul':
        value = left * right
    else:
        raise ValueError(operation)
    return word(value)


def relation(condition, left, right):
    left = word(left)
    right = word(right)
    if condition.endswith('s'):
        left = signed(left)
        right = signed(right)
        condition = condition[:-1]
    elif condition.endswith('u'):
        condition = condition[:-1]
    if condition == 'eq':
        return left == right
    if condition == 'ne':
        return left != right
    if condition == 'ge':
        return left >= right
    if condition == 'gt':
        return left > right
    if condition == 'le':
        return left <= right
    if condition == 'lt':
        return left < right
    raise ValueError(condition)


def unary(operation, value, right=0, flag=False):
    value = word(value)
    if operation in {'mov', 'movi'}:
        return value
    if operation == 'extbz':
        return value & 255
    if operation == 'extbs':
        return word(signed(value, 8))
    if operation == 'exthz':
        return value & 65535
    if operation == 'exths':
        return word(signed(value, 16))
    if operation == 'clz':
        return 32 - value.bit_length()
    if operation == 'ff1':
        return (value & -value).bit_length()
    if operation == 'swab':
        return int.from_bytes(value.to_bytes(4, 'big'), 'little')
    if operation == 'bitrev':
        return int(f'{value:032b}'[::-1], 2)
    if operation == 'cmov':
        return value if flag else word(right)
    raise ValueError(operation)


def shift(operation, value, count):
    value = word(value)
    count &= 31
    if operation == 'sll':
        return word(value * (1 << count))
    if operation == 'srl':
        return value // (1 << count)
    if operation == 'sra':
        return word(signed(value) // (1 << count))
    if operation == 'ror':
        return word((value >> count) | (value << ((32 - count) & 31)))
    raise ValueError(operation)


def division(operation, left, right, bits):
    mask = (1 << bits) - 1
    if operation.startswith('s'):
        left = signed(left, bits)
        right = signed(right, bits)
    else:
        left &= mask
        right &= mask
    if right == 0 or (left == -(1 << (bits - 1)) and right == -1):
        raise ValueError('Nonportable C division case')
    quotient = abs(left) // abs(right)
    if (left < 0) != (right < 0):
        quotient = -quotient
    value = left - quotient * right if operation.endswith('mod') else quotient
    return value & mask


def label(name, offset=0):
    return {'symbol': name, 'offset': offset}


def basic(recipe):
    return {
        'schema_version': 1,
        'recipe': copy.deepcopy(recipe),
        'form': recipe.get('form'),
        'basis': recipe.get('basis', 'vendor-gcc-rtl-and-independent-math'),
        'assembly': [],
        'initial': {'pc': BASE, 'registers': {}, 'memory': {}},
        'dumps': {},
        'steps': 1,
        'expect': {
            'status': 'step', 'pc': label('case_end'),
            'registers': {'0': 0, '1': TOP}, 'flag': False,
        },
    }


def set_initial(case, register, value):
    if register != 0:
        case['initial']['registers'][str(register)] = word(value)


def flag_prefix(case, enabled):
    case['assembly'].append('bn.sfeqi r0,0' if enabled else 'bn.sfnei r0,0')
    case['steps'] += 1
    case['expect']['flag'] = enabled


def finish(case):
    if case['recipe']['kind'] not in {'runtime', 'call'}:
        case['expect']['registers'] = {
            **case['initial']['registers'],
            **case['expect']['registers'],
        }
    case['assembly'].append('case_end:')
    if case['form']:
        case['expect']['needed_coverage'] = {case['form']: 1}
    if case['expect']['status'] in {'step', 'trap', 'exit'} and case['recipe']['kind'] not in {'runtime', 'call'}:
        case['expect']['steps'] = case['steps']
    return case


def build(recipe, forms=None):
    if forms is None:
        forms, _ = catalogue()
    kind = recipe['kind']
    case = basic(recipe)
    form = forms[recipe['form']] if recipe.get('form') else None
    registers = recipe.get('registers', {'D': 3, 'A': 4, 'B': 5})
    immediates = recipe.get('immediates', {})
    if recipe.get('preflag') is not None:
        flag_prefix(case, recipe['preflag'])
    case['assembly'].append('test_instruction:')

    if kind in {'binary', 'compare', 'shift', 'unary'}:
        left_register = registers.get('A', registers.get('D', 3))
        if form['execution'] == 'bt_add':
            left_register = registers['D']
        left = word(recipe['left'])
        right = word(recipe.get('right', 0))
        if left_register == 0:
            left = 0
        set_initial(case, left_register, left)
        if 'B' in form['fields']:
            if registers['B'] == 0:
                right = 0
            set_initial(case, registers['B'], right)
        elif form['execution'] == 'bt_add' and 'A' in form['fields']:
            if registers['A'] == left_register:
                right = left
            set_initial(case, registers['A'], right)
        elif form['immediates']:
            right = word(immediates[form['immediates'][0]])
        if kind == 'binary':
            value = binary(recipe['operation'], left, right)
        elif kind == 'compare':
            value = None
            case['expect']['flag'] = relation(recipe['condition'], left, right)
        elif kind == 'shift':
            value = shift(recipe['operation'], left, right)
        else:
            if form['execution'] == 'b_movi':
                left = word(immediates[form['immediates'][0]])
            value = unary(recipe['operation'], left, right, case['expect']['flag'])
        case['assembly'].append(render(form, registers, immediates))
        if value is not None:
            case['expect']['registers'][str(registers['D'])] = value

    elif kind in {'branch', 'jump'}:
        offset_letter = form['immediates'][-1] if form['immediates'] else None
        encoded_immediates = dict(immediates)
        if form['execution'] == 'b_ja':
            encoded_immediates[offset_letter] = signed(recipe['target'])
        elif offset_letter:
            encoded_immediates[offset_letter] = 'test_instruction' + f"{recipe['offset']:+d}"
        if kind == 'branch':
            left = word(recipe.get('left', 0))
            right = word(recipe.get('right', 0))
            if 'A' in form['fields']:
                set_initial(case, registers['A'], left)
                set_initial(case, registers['B'], right)
            elif 'B' in form['fields']:
                set_initial(case, registers['B'], left)
                right = word(immediates[form['immediates'][0]])
            if recipe['condition'] in {'f', 'nf'}:
                taken = case['expect']['flag'] == (recipe['condition'] == 'f')
            else:
                taken = relation(recipe['condition'], left, right)
            if taken:
                case['expect']['pc'] = label('test_instruction', recipe['offset'])
        else:
            if form['execution'] == 'b_ja':
                set_initial(case, 9, recipe['left'])
                case['expect']['pc'] = word(recipe['target'])
            elif form['execution'] in {'b_j', 'b_jal'}:
                case['expect']['pc'] = label('test_instruction', recipe['offset'])
            else:
                source = 9 if form['execution'] == 'b_return' else registers['A']
                set_initial(case, source, recipe['target'])
                case['expect']['pc'] = word(recipe['target'])
            if form['execution'] in {'b_jal', 'b_jalr'}:
                case['expect']['registers']['9'] = label('case_end')
        case['assembly'].append(render(form, registers, encoded_immediates))

    elif kind == 'memory':
        width = recipe['width']
        target = recipe['address']
        offset = next(iter(immediates.values()))
        base = word(target - offset)
        set_initial(case, registers['A'], base)
        value = word(recipe['value'])
        data = value.to_bytes(4, 'big')[-width:]
        sentinel = bytes.fromhex('123456789abcdef0')
        if recipe['mode'] == 'load':
            if not recipe.get('fault'):
                case['initial']['memory'][str(target)] = data.hex()
            set_initial(case, registers['D'], 0xdeadbeef)
            case['expect']['registers'][str(registers['D'])] = int.from_bytes(data, 'big')
        else:
            set_initial(case, registers['B'], value)
            if not recipe.get('fault'):
                case['initial']['memory'][str(target)] = sentinel[:width].hex()
                case['dumps'][str(target)] = width
                case['expect']['memory'] = {str(target): data.hex()}
        case['assembly'].append(render(form, registers, immediates))
        if recipe.get('fault'):
            case['expect']['status'] = 'fault'
            case['expect']['pc'] = label('test_instruction')
            case['expect']['registers'].pop(str(registers.get('D', -1)), None)
            case['expect']['error_contains'] = recipe['fault']

    elif kind == 'atomic':
        case['profile'] = 'compiler'
        case['expect']['registers']['1'] = 0x44000000
        # Compiler-visible contract from gcc/config/ba/ba-sync.md in the
        # pinned vendor GCC archive; static alias vectors are in atomics.json.
        # https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/gcc-4.7.4-ba-r36379.tar.xz
        address = recipe['address']
        observed = word(recipe['left'])
        operand = word(recipe['right'])
        set_initial(case, registers['A'], operand)
        set_initial(case, registers['B'], address)
        case['initial']['memory'][str(address)] = f'{observed:08x}'
        case['dumps'][str(address)] = 4
        if recipe['operation'] == 'aadd':
            value = word(observed + operand)
            set_initial(case, registers['D'], 0xdeadbeef)
            case['expect']['registers'][str(registers['D'])] = value
        else:
            expected = word(recipe['expected'])
            set_initial(case, registers['D'], expected)
            matched = observed == expected
            value = operand if matched else observed
            case['expect']['flag'] = not matched
            case['expect']['registers'][str(registers['D'])] = None if matched else observed
        case['expect']['memory'] = {str(address): f'{value:08x}'}
        case['assembly'].append(render(form, registers, immediates))

    elif kind == 'multi':
        count = (2, 3, 4, 8)[recipe['selector']]
        first = recipe['first']
        address = recipe['address']
        values = [word(recipe['value'] + index * 0x1020304) for index in range(count)]
        registers = {'A': recipe['base_register'], 'D': first, 'B': first}
        immediates = {'K': recipe['offset'], 'C': recipe['selector']}
        set_initial(case, registers['A'], address - recipe['offset'])
        if form['execution'] == 'b_mlwz':
            case['initial']['memory'][str(address)] = ''.join(f'{value:08x}' for value in values)
            case['expect']['registers'].update({str(first + i): value for i, value in enumerate(values)})
        else:
            for index, value in enumerate(values):
                set_initial(case, first + index, value)
            if first <= registers['A'] < first + count:
                values[registers['A'] - first] = word(address - recipe['offset'])
                set_initial(case, registers['A'], address - recipe['offset'])
            case['dumps'][str(address)] = count * 4
            case['expect']['memory'] = {str(address): ''.join(f'{value:08x}' for value in values)}
        case['assembly'].append(render(form, registers, immediates))

    elif kind == 'frame':
        count = recipe['count']
        extra = recipe['extra']
        size = 4 * (count + extra)
        values = [word(recipe['value'] + index * 0x1020304) for index in range(count)]
        initial_sp = TOP if form['execution'] == 'l_entri' else TOP - size
        set_initial(case, 1, initial_sp)
        if form['execution'] == 'l_entri':
            for index, value in enumerate(values):
                set_initial(case, 9 + index, value)
            case['expect']['registers']['1'] = TOP - size
            if count:
                address = TOP - 4 * count
                data = b''.join(value.to_bytes(4, 'big') for value in reversed(values))
                case['dumps'][str(address)] = len(data)
                case['expect']['memory'] = {str(address): data.hex()}
        else:
            case['expect']['registers']['1'] = TOP
            for index, value in enumerate(values):
                case['initial']['memory'][str(TOP - 4 * (index + 1))] = value.to_bytes(4, 'big').hex()
                case['expect']['registers'][str(9 + index)] = value
            if form['execution'] == 'b_reti':
                if count:
                    case['expect']['pc'] = values[0]
                else:
                    set_initial(case, 9, BASE + 0x100)
                    case['expect']['pc'] = BASE + 0x100
        case['assembly'].append(render(form, {}, {'F': count, 'N': extra}))

    elif kind == 'runtime':
        bits = recipe['bits']
        left = recipe['left']
        right = recipe['right']
        value = division(recipe['operation'], left, right, bits)
        if bits == 32:
            set_initial(case, 3, left)
            set_initial(case, 4, right)
            case['expect']['registers']['3'] = value
            exit_code = value
        else:
            set_initial(case, 3, left >> 32)
            set_initial(case, 4, left)
            set_initial(case, 5, right >> 32)
            set_initial(case, 6, right)
            case['expect']['registers']['3'] = value >> 32
            case['expect']['registers']['4'] = word(value)
            exit_code = value >> 32
        case['runtime'] = True
        case['expect'].pop('flag')
        case['assembly'].extend(['bn.jal ' + recipe['helper'], 'bt.addi r0,1'])
        case['expect']['status'] = 'exit'
        case['expect']['exit_code'] = word(exit_code)
        case['steps'] = 100000
        case['max_steps'] = True

    elif kind == 'syscall':
        syscall_case(case, recipe)

    elif kind == 'call':
        values = recipe['values']
        for index, value in enumerate(values[:6]):
            set_initial(case, 3 + index, value)
        preserved = {str(register): word(0x12345600 + register) for register in range(10, 17)}
        case['initial']['registers'].update(preserved)
        case['expect']['registers'].update(preserved)
        case['initial']['memory'][str(TOP - 8)] = ''.join(f'{word(value):08x}' for value in values[6:])
        count = recipe['count']
        extra = recipe['extra']
        size = 4 * (count + extra)
        case['assembly'].extend([
            'bn.addi r1,r1,-8', 'bn.jal callee', 'returned:',
            'bn.addi r1,r1,8', 'bt.addi r0,1', 'after_exit:', 'callee:',
            f'bn.entri {count},{extra}',
        ])
        for register in range(4, 9):
            case['assembly'].append(f'bn.add r3,r3,r{register}')
        case['assembly'].extend([
            f'bg.lwz r4,{size}(r1)', f'bg.lwz r5,{size + 4}(r1)',
            'bn.add r3,r3,r4', 'bn.add r3,r3,r5',
        ])
        for register in range(9, 9 + count):
            case['assembly'].append(f'bt.movi r{register},7')
        case['assembly'].append(f'bn.reti {count},{extra}')
        value = word(sum(values))
        case['expect']['status'] = 'exit'
        case['expect']['exit_code'] = value
        case['expect']['pc'] = label('after_exit')
        case['expect']['registers']['3'] = value
        case['expect']['registers']['9'] = label('returned')
        case['steps'] = 100
        case['max_steps'] = True

    elif kind == 'negative':
        case['assembly'].extend(recipe['assembly'])
        for register, value in recipe.get('initial_registers', {}).items():
            set_initial(case, int(register), value)
        case['expect']['status'] = 'fault'
        case['expect']['pc'] = label('test_instruction')
        case['expect']['error_contains'] = recipe['error']

    elif kind == 'elf':
        case['elf'] = malformed_elf(recipe['mutation']).hex()
        case['expect']['status'] = 'fault'
        case['expect'].pop('pc')
        case['expect']['error_contains'] = recipe['error']

    elif kind == 'profile':
        case['profile'] = 'compiler'
        case['initial']['pc'] = recipe['pc']
        case['initial']['registers'] = {str(key): value for key, value in recipe.get('registers', {}).items()}
        case['assembly'].extend(recipe['assembly'])
        case['steps'] = recipe.get('steps', 1)
        case['expect']['registers']['1'] = 0x44000000
        case['expect']['registers'].update({str(key): value for key, value in recipe.get('results', {}).items()})
        case['expect']['status'] = recipe.get('status', 'step')
        if case['expect']['status'] == 'fault':
            case['expect']['pc'] = label('test_instruction')
            case['expect']['error_contains'] = recipe['error']
        if case['expect']['status'] == 'exit':
            case['expect']['pc'] = recipe['result_pc']
            case['expect']['exit_code'] = recipe['exit_code']

    else:
        raise ValueError(kind)
    return finish(case)


def syscall_case(case, recipe):
    call = recipe['call']
    fd = recipe['fd']
    address = recipe['address']
    count = recipe['count']
    data = bytes.fromhex(recipe['data'])
    set_initial(case, 3, fd)
    set_initial(case, 4, address)
    set_initial(case, 5, count)
    set_initial(case, 11, call)
    case['assembly'].append('bt.addi r0,6')
    if recipe.get('closed'):
        case['assembly'] = [
            'bt.addi r0,6', f'bw.ori r11,r0,{signed(call)}', 'test_instruction:', 'bt.addi r0,6',
        ]
        set_initial(case, 11, 6)
        case['steps'] = 3
    valid = fd in ((1, 2) if call == 4 else (0,) if call == 3 else (0, 1, 2))
    valid = valid and not recipe.get('closed')
    value = MASK - 8 if not valid else 0
    if call not in (3, 4, 6, 21, 22):
        value = word(-88)
    elif valid and call == 21:
        value = 1
    elif valid and call == 4:
        if data:
            case['initial']['memory'][str(address)] = data.hex()
        case['expect']['stdout_hex' if fd == 1 else 'stderr_hex'] = data[:count].hex()
        value = count
    elif valid and call == 3:
        case['input_hex'] = data.hex()
        copied = data[:count]
        size = max(1, count)
        case['initial']['memory'][str(address)] = 'a5' * size
        case['dumps'][str(address)] = size
        case['expect']['memory'] = {str(address): (copied + bytes([0xa5]) * (size - len(copied))).hex()}
        value = len(copied)
    elif valid and call == 22:
        status = bytearray(60)
        status[4:8] = (0x2000).to_bytes(4, 'big')
        case['dumps'][str(address)] = 60
        case['expect']['memory'] = {str(address): status.hex()}
    case['expect']['registers']['11'] = value
    if recipe.get('fault'):
        case['initial']['memory'] = {}
        case['dumps'] = {}
        case['expect'].pop('memory', None)
        case['expect'].pop('stdout_hex', None)
        case['expect'].pop('stderr_hex', None)
        case['expect']['status'] = 'fault'
        case['expect']['pc'] = label('test_instruction')
        case['expect']['error_contains'] = recipe['fault']
        case['expect']['registers']['11'] = call


def malformed_elf(mutation):
    ident = b'\x7fELF\x01\x02\x01\x00\x03' + bytes(7)
    header = struct.pack('>16sHHIIIIIHHHHHH', ident, 2, 0x8472, 1,
        BASE, 52, 0, 0x201, 52, 32, 1, 40, 0, 0)
    segment = struct.pack('>IIIIIIII', 1, 0x100, BASE, BASE, 2, 2, 5, 1)
    # Vendor-assembled b.nop1, also used in tools/check-ba2-loader.py. It is
    # not executed in malformed-header cases that the loader must reject.
    data = bytearray((header + segment).ljust(0x100, b'\0') + bytes.fromhex('0018'))
    if mutation['field'] == 'truncate':
        return data[:mutation['value']]
    offset = mutation['offset']
    width = mutation['width']
    data[offset:offset + width] = mutation['value'].to_bytes(width, 'big')
    return data


def pair(index, rng):
    if index < len(PAIRS):
        return PAIRS[index]
    index -= len(PAIRS)
    if index % 2 == 0 or index // 2 >= len(WORDS) ** 2:
        return rng.getrandbits(32), rng.getrandbits(32)
    index //= 2
    return WORDS[index // len(WORDS)], WORDS[index % len(WORDS)]


def recipes(form, letters, seed):
    rng = random.Random(seed ^ int.from_bytes(hashlib.sha256(form['name'].encode()).digest()[:8], 'big'))
    execution = form['execution']
    for index in range(1000000):
        left, right = pair(index, rng)
        registers = dict(REGISTERS[index % len(REGISTERS)])
        immediate_values = {}
        for field in form['immediates']:
            values = boundary_immediates(letters[field])
            immediate_values[field] = values[index % len(values)]
        recipe = {
            'form': form['name'], 'left': left, 'right': right,
            'registers': registers, 'immediates': immediate_values,
            'preflag': bool(index % 2),
        }
        if execution in BINARY:
            recipe.update(kind='binary', operation=BINARY[execution])
        elif execution in UNARY:
            recipe.update(kind='unary', operation=UNARY[execution])
        elif execution in SHIFTS:
            counts = (0, 1, 7, 15, 16, 30, 31, 32, 33, 63, 64, 255, MASK)
            right = counts[index % len(counts)]
            recipe.update(kind='shift', operation=SHIFTS[execution], right=right)
            if not form['immediates'] and right > 31:
                recipe['basis'] = 'model-register-shift-mask-policy'
        elif execution.startswith('l_sf'):
            recipe.update(kind='compare', condition=execution[4:])
            registers['D'] = 3
        elif execution in {'b_j', 'b_jal', 'b_ja', 'b_jr', 'b_jalr', 'b_return'}:
            recipe.update(kind='jump', target=BASE + (0, 1, 3, 0x100, 0x7ffff)[index % 5])
            if execution == 'b_ja':
                recipe['target'] = WORDS[index % len(WORDS)]
            if form['immediates']:
                recipe['offset'] = immediate_values[form['immediates'][-1]]
            registers['A'] = (3, 9, 16)[index % 3]
        elif execution.startswith('b_b'):
            recipe.update(kind='branch', condition=execution[3:])
            if execution in {'b_bf', 'b_bnf'}:
                recipe['condition'] = 'f' if execution == 'b_bf' else 'nf'
            recipe['offset'] = immediate_values[form['immediates'][-1]]
        elif execution in {'b_aadd', 'b_cmpxchg'}:
            recipe.update(kind='atomic', operation='aadd' if execution == 'b_aadd' else 'cmpxchg',
                address=RAM + 0x100 + 4 * (index % 13),
                basis='vendor-gcc-atomic-RTL-partial-single-thread-contract')
            registers.update(D=3, A=4, B=5)
            if execution == 'b_cmpxchg':
                recipe['expected'] = left if (index // 2) % 2 == 0 else word(left ^ 1)
        elif execution in MEMORY:
            mode, width = MEMORY[execution]
            recipe.update(kind='memory', mode=mode, width=width, address=RAM + 0x100 + width * (index % 13), value=left)
            registers.update(D=3, A=4, B=5)
        elif execution in {'b_mlwz', 'b_msw'}:
            selector = index % 4
            count = (2, 3, 4, 8)[selector]
            first = (2, 3, 8, 16 - count)[index % 4]
            recipe.update(kind='multi', selector=selector, first=first, address=RAM + 0x200,
                offset=(0, 4, 8, 252)[index % 4], base_register=first if index % 2 else 2, value=left)
        elif execution in {'l_entri', 'b_reti', 'l_rtnei'}:
            recipe.update(kind='frame', count=index % 8, extra=(0, 1, 2, 127, 254, 255)[index % 6], value=left)
        else:
            raise ValueError('No independent recipe for ' + form['name'])
        yield recipe
