# Csmith campaign

This generates random C programs with Csmith, keeps every generated source,
and builds each one with the vendor GCC 4.7.4 and with BA2 GCC (15.3 for the
recorded campaign) at `-O0`, `-Os` and `-O2`, as native code and with slim
LTO, then compares their output on the simulator with the same program built
for the host. LTO uses one job. Every generator, compiler, linker, host
program and simulator run goes through the shared [worker](../campaign/README.md),
with its timeout inside, so waiting for a slot doesn't use up a test's time.

## Setting up

Csmith is pinned to commit
[0cdc710](https://github.com/csmith-project/csmith/tree/0cdc710315cfee9035e22ef4363ca479270d1934),
which reports version 2.4.0. Its generated C and runtime headers are used
unchanged; the copied headers keep Csmith's notices, and `generator.json`
records their hashes. Building it needs a host C++ compiler, CMake and m4; the
configure step and a serial build run as two separate worker steps. Nothing is
installed or written to the source tree.

```sh
git clone https://github.com/csmith-project/csmith "$CSMITH_SOURCE"
git -C "$CSMITH_SOURCE" checkout --detach 0cdc710315cfee9035e22ef4363ca479270d1934
python3 tools/csmith/prepare.py --source "$CSMITH_SOURCE" \
  --output "$GENERATOR_OUTPUT" --worker-prefix "$WORKER_PREFIX_JSON"
```

The host reference has to be a 32 bit build, so `int`, `long` and pointers
have BA2's sizes. Use a host GCC that can generate 32 bit x86 code, the host's
existing 32 bit C library and libgcc, and the vendor's unchanged newlib C
headers:

```sh
python3 tools/csmith/prepare_host32.py --compiler "$HOST_GCC" \
  --compiler-include "$HOST_GCC_INCLUDE" --c-headers "$VENDOR_C_HEADERS" \
  --libc "$HOST_LIBC32_DIRECTORY" --libgcc "$HOST_LIBGCC32_FILE" \
  --output "$HOST_REFERENCE" --worker-prefix "$WORKER_PREFIX_JSON"
```

This runs a small 32 bit probe that checks the sizes of `char`, `short`,
`int`, `long`, `long long` and pointers, and that `char` is signed, and records
the hashes of the runtime and headers and the alignment of 64 bit values.
Newlib supplies the declarations and the host's C library runs the program;
the generated programs only use integers, memory and `printf`. The host is
little endian while BA2 is big endian, so the default profile hashes typed
values rather than raw bytes.

## Running

```sh
python3 tools/csmith/campaign.py --generator "$GENERATOR_OUTPUT/generator.json" \
  --old "$VENDOR_TOOLCHAIN" --new "$MODERN_TOOLCHAIN" \
  --host-cc "$HOST_REFERENCE/cc32" --host-manifest "$HOST_REFERENCE/host32.json" \
  --simulator "$SIMULATOR" --worker-prefix "$WORKER_PREFIX_JSON" \
  --output "$CAMPAIGN_OUTPUT" --seed-start 1 --count 1000
```

The worker file is the one the main README describes; use the same slot
directory as the other campaigns. The runner checks the host reference's
recorded compiler, runtime and header hashes before it starts.

## What it generates and compares

The default profile, `portable-aligned`, makes `int` and pointers four bytes
and leaves out unions, bitfields and packed structures, decided before any
seed is chosen. That avoids differences in target layout and inactive union
members, and pointers to packed members that BA2 can't access unaligned. It
keeps structures, arrays, pointers, volatile accesses and 64 bit arithmetic,
and Csmith's usual safety wrappers. No compiler option that relaxes overflow
or aliasing rules is used.

The older `portable` profile is still there, unchanged, to reproduce its
results. It leaves out unions and bitfields but keeps packed structures. Its
seed 8 takes a `uint32_t *` to a packed member that isn't four byte aligned on
BA2, so its mismatches say nothing about the compilers; see
[`repros/README.md`](repros/README.md). The aligned profile runs seed 8 again,
with its own settings, rather than skipping it.

Each program has at most four functions besides `main`, blocks three deep and
expressions of complexity six. These limits are set up front, not chosen after
seeing results. Seeds 1 to 1,000 are the default range. Every seed in the range
is attempted, and none is replaced when it fails, times out or reaches the
instruction limit. A seed whose generation fails, or whose host reference
times out, doesn't run all of its builds; see below.

The host runs each program at `-O0` and `-O2`. In the two portable profiles,
when the two host checksums agree, they become the expected result for the
twelve BA2 builds. When they don't, or the host run fails, the BA2 builds
still run, recorded as having no reference rather than as passing. The
reference must be a 32 bit build: Csmith's `--int-size 4` changes what it
generates but not how a 64 bit host compiler promotes long constants.

When both host runs of a portable profile program time out, there is no
checksum to compare with. The runner keeps both timeouts, runs only the two
native `-O0` builds on the simulator to see whether they finish, for up to one
million instructions by default (`--reference-probe-steps`), and records the
other ten builds as `not_run_reference_timeout` without building them. Such a
seed is neither replaced nor counted as passing. A seed whose generation
failed records its builds as `blocked_generation`. Runs with larger limits are
recorded separately.

`--profile ba-abi` keeps Csmith's default unions and bitfields. Since the
host's layout differs, it still runs the host builds but doesn't use their
results: it compares the BA2 builds with the vendor compiler's native `-O0`
result on the simulator instead. That compares the two compilers on
the same simulator; it doesn't check the simulator. To run both profiles, pass
both.

The programs use the vendor's unchanged `crt0` and C library, the matching
libgcc, and empty `_init` and `_fini`. `link.ld` uses the simulator's
`compiler` profile: 8 MiB of flash at `0x00080000`, 1 GiB of RAM at
`0x04000000` and the stack at `0x44000000`, which is not the JN5169's memory.

## Records

- `campaign.json` records the seeds, generator settings, header and source
  hashes, and the compilers.
- Each program records its source hash, the generator command, and the host
  commands and checksums.
- Each BA2 build keeps its compile and link commands, its ELF and hash, the
  simulator's identity, the checksum, the instructions it ran, and any error
  or limit it hit.
- `commands.jsonl` keeps every command and its exit status.

The summaries count every planned and finished build, and separately the
simulator runs, the passing comparisons and the builds not run. A finished
build can record a limit or a reason it didn't run, so it isn't necessarily a
comparison.

## Resuming and replaying

The runner picks up where it stopped in the same output directory; a changed
generator or compiler needs a new one. `--stage prepare` only generates the
programs and host references, and a second runner with
`--stage target --wait-inputs` can build and run them as they appear, sharing
the same slots. Neither holds a slot while it waits.

After a simulator fix, `--stage target --replay` runs the saved ELF files
again. The earlier results and logs stay in each build's history. The
simulator path may be a symlink to a simulator file that is never changed in
place. To move to a new build, replace the symlink atomically. Each run
resolves it once, hashes that file, runs it and records its fingerprint, so the
recorded hash matches the file that ran, and results keep the simulator they
ran on until they are replayed.
`--pause-file PATH` makes the runner finish the current seed and exit with 75
when that file exists.

Continuing a target stage checks the saved source hash, and a replay checks the
saved ELF hash. A replay moves the current result into the history before
replacing the logs, so an interrupted replay can't leave an old pass next to
new partial output. Each profile may be selected only once.

Instruction limits and timeouts are recorded as their own kinds of result, and
a failed build is never dropped from the plan. To investigate a mismatch or a
fault, reduce the saved source with its exact command, then run the reduced
program and the original builds again.

Passing this campaign means those programs behave the same on the simulator.
It isn't a check against real BA2 hardware or timing.

`python3 tools/csmith/test_campaign.py` tests the runner itself: the host
reference checks, rejecting a profile given twice, checking target sources,
the ELF checks on replay, and recovering from an interruption. It uses
temporary files and stand in commands, and doesn't run a compiler or a
generated program.
