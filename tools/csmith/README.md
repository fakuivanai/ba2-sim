# Csmith compiler campaign

This runs an immutable Csmith generator, preserves each generated source, and
compares GCC 4.7.4 and the BA2 GCC 15 port at O0, Os and O2, both natively and
with slim LTO. LTO uses one job. Every generator, compiler, linker, host program
and simulator process obtains a lease from the shared two-worker wrapper.
The timeout runs inside the lease, so queue time cannot consume a test's limit.

Csmith is pinned to
[0cdc710315cfee9035e22ef4363ca479270d1934](https://github.com/csmith-project/csmith/tree/0cdc710315cfee9035e22ef4363ca479270d1934),
which reports version 2.4.0. Its generated C and runtime headers stay
unmodified. The copied runtime headers retain Csmith's notices and their hashes
are recorded in `generator.json`. Build products stay outside this repository;
`prepare.py` does not install system packages or write to the source tree.

```sh
git clone https://github.com/csmith-project/csmith "$CSMITH_SOURCE"
git -C "$CSMITH_SOURCE" checkout --detach 0cdc710315cfee9035e22ef4363ca479270d1934
python3 tools/csmith/prepare.py --source "$CSMITH_SOURCE" \
  --output "$GENERATOR_OUTPUT" --worker-prefix "$WORKER_PREFIX_JSON"
```

For a C32 reference, use a host GCC with its x86-32 code generator, existing
x86-32 GNU libc/libgcc files, and the vendor's unmodified newlib C headers:

```sh
python3 tools/csmith/prepare_host32.py --compiler "$HOST_GCC" \
  --compiler-include "$HOST_GCC_INCLUDE" --c-headers "$VENDOR_C_HEADERS" \
  --libc "$HOST_LIBC32_DIRECTORY" --libgcc "$HOST_LIBGCC32_FILE" \
  --output "$HOST_REFERENCE" --worker-prefix "$WORKER_PREFIX_JSON"
```

Prepare this reference before starting a portable campaign. The runner requires
its manifest and validates the recorded compiler, runtime and C header hashes.
The preparer executes
a native Linux32 probe with static assertions for byte, short, int, long,
pointer and long-long widths, and signed char. It records runtime/header
hashes and observed 64-bit alignment. It needs no package installation.
Newlib supplies ordinary C declarations; the program executes against native
x86-32 libc and libgcc. Generated Csmith programs in this profile only use
ordinary integer, memory and printf interfaces, not OS-specific structure
interfaces. The little-endian host still differs from BA2's data layout;
the portable profile hashes typed values rather than object representations.

Run the campaign with the prepared reference:

```sh
python3 tools/csmith/campaign.py --generator "$GENERATOR_OUTPUT/generator.json" \
  --old "$VENDOR_TOOLCHAIN" --new "$MODERN_TOOLCHAIN" \
  --host-cc "$HOST_REFERENCE/cc32" --host-manifest "$HOST_REFERENCE/host32.json" \
  --simulator "$SIMULATOR" --worker-prefix "$WORKER_PREFIX_JSON" \
  --output "$CAMPAIGN_OUTPUT" --seed-start 1 --count 1000
```

The prefix file is a JSON argv array ending in `--`, for example the Python
interpreter, `tools/campaign/worker.py`, `--slots`, the shared slot directory,
then `--`. Use the same slot directory as the other stress campaigns. The
generator build uses host C++, CMake and m4 and builds serially under one lease.

## Inputs and comparison rules

The default `portable-aligned` profile sets the generator's int and pointer
sizes to four bytes and excludes unions, bitfields and packed structures before
selecting any seeds. It avoids target-layout and inactive-union representation
differences, and escaped packed-member pointers that may be misaligned on BA2.
It retains structures, arrays, pointers, volatile accesses and 64-bit integer
arithmetic. Csmith's ordinary safety wrappers remain enabled; no compiler
overflow or aliasing flags are weakened.

The earlier `portable` profile remains available unchanged for reproducing its
alignment-sensitive population. It excludes unions and bitfields but retains
Csmith's default packed structures. Seed8 from that population takes a
`uint32_t*` to a packed field whose native BA2 address is not four-byte aligned.
Its mismatches remain recorded separately; they are not compiler-correctness
evidence for a well-defined strict-alignment program. See `repros/README.md`.
The aligned campaign includes that seed number again with its explicitly
different generator settings, rather than dropping it from the seed interval.

The generator bounds each program to four functions, block depth three and
expression complexity six. These are recorded resource bounds, not a list of
programs selected after observing results. Every configured seed is attempted.
The default fixed seed interval is 1 through 1000. No seed is replaced when it
fails, times out or reaches the model's instruction limit.

Each portable input runs on the host at O0 and O2. Those checksums must agree
before they become an expected result for the twelve BA2 configurations. A
host disagreement or failure remains explicit, and the BA2 executions still
run with an unavailable oracle rather than being called passes.
Use an ILP32 reference for this requirement: `--int-size 4` controls generation
but does not change a native LP64 compiler's long-literal promotions. An LP64
host observation alone is insufficient to classify a later C32 discrepancy.

If both host executions time out, no checksum oracle exists. The runner keeps
both limits, attempts only old/new native O0 termination probes capped at one
million instructions, and records the remaining ten configurations as
`not_run_reference_timeout`. It does not reroll that seed or count those records
as passing executions. Larger-budget revisits remain separate recorded runs.

`--profile ba-abi` preserves the generator's union and bitfield defaults. It
records host observations but compares BA2 results with the old compiler's O0
native result because the host has a different data layout. This is a
same-model differential control, not independent validation of the emulator.
Pass both profile arguments to plan both sets explicitly.

The target uses the unmodified vendor crt0 and C library, matching libgcc,
and empty `_init`/`_fini` hooks for these C programs. `link.ld` selects the
simulator's `compiler` profile: 8 MiB of flash at 0x00080000 and 1 GiB of RAM
at 0x04000000, with SP at 0x44000000. It does not represent JN5169 capacity.

## Records, continuation and failures

`campaign.json` records seeds, generator settings, header/source hashes and
compiler identities. Each input records its source hash, generator command,
host commands and checksums. Every target configuration retains its compile
and link commands, ELF and hash, simulator identity, checksum, instruction
coverage and error or limit. `commands.jsonl` retains exact leaf commands and
exit statuses. Summaries count every planned and completed configuration.
They separately count actual target execution attempts, passing comparisons
and configurations left unexecuted. A completed outcome record may describe a
limit or explicit not-run reason; it is not necessarily an executed comparison.

The runner resumes completed inputs and configurations in the same output
directory. Changed generator/compiler inputs require a new directory.
`--stage prepare` generates inputs and host references only. A concurrent
`--stage target --wait-inputs` process can consume those inputs through the same
worker leases. Neither coordinator reserves a slot while waiting for work.

After a simulator fix, `--stage target --replay` reuses the saved ELFs. Previous
execution receipts and logs stay in each configuration's history. The stable
simulator path may be an atomically updated symlink to an immutable model file.
Every execution resolves it once, hashes and executes that immutable file, and
records its returned source build ID. Earlier configurations retain their own
model identities until explicitly replayed. `--pause-file PATH` finishes the
current seed and exits75 before starting another when that file exists.
Target-only continuation validates the saved source hash. Replay validates the
saved ELF hash and removes the current receipt after preserving its history,
before replacing execution logs, so an interrupted replay cannot leave a stale
passing receipt beside partial outputs. Profiles may be selected only once.

Instruction limits and timeouts are separate result classes, and a failed
configuration is never silently removed from the planned matrix. Reduce a
checksum mismatch or fault from its retained source and exact command, then
rerun the reduced reproducer and the original matrix.

Passing this campaign validates those programs on the software model. It does
not supply an independent BA2 CPU oracle, timing tests or hardware qualification.

Run `python3 tools/csmith/test_campaign.py` to check host-contract enforcement,
duplicate-profile rejection, target source validation, replay ELF integrity
and interruption recovery. These tests use temporary files and mocked leaf
commands; they do not execute a compiler or generated test program.
