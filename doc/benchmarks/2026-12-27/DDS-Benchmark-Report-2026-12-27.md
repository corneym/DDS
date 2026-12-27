# DDS on Windows

**Throughput, memory and reproducibility · 27 December 2026 · DDS 2.9.0**

## Double Dummy Solver on Windows

**For bulk bridge analysis on the tested workstation, use the Windows threading backend with 32 threads and up to 1,280 deals per call.** This combination gave the highest measured throughput. Smaller jobs can run immediately without filling a batch.

**120.53 deals/s** at 32 threads · **15.74×** single-thread throughput · **975** timed trials checked.

### What changed the result

Larger batches gave the solver more boards to schedule together. With 32 threads and the same 1,280 deals per trial, increasing the batch from 32 to 1,280 reduced the number of DLL calls from 40 to one. Throughput rose by **65.79%**. The last doubling, from 640 to 1,280, added only **1.77%**.

**Batch comparison at 32 threads  /  deals per second by deals per call**

```mermaid
xychart-beta
    x-axis ["32", "160", "320", "640", "1280"]
    y-axis "Deals/s" 0 --> 140
    bar [69.354, 103.160, 109.769, 112.979, 114.984]
```

> **Why two rates appear.** The batch experiment measured 114.98 deals/s. A separate thread experiment measured 120.53 deals/s at the same nominal setting. Use comparisons within each experiment to estimate gains.

### Scope of the evidence

The eight timing datasets cover 528,000 deal evaluations, including repeated inputs. Their durations and rates were checked against the raw files. Windows testing also confirmed the three reference hands for each of the two updated PBN functions.

The timed runs preceded the final PBN changes. They measure binary table calculation. The later memory changes protect callers with limited stack space. No speed gain is attributed to those edits.

[corneym/DDS](https://github.com/corneym/DDS)   •   [Pinned source](https://github.com/corneym/DDS/tree/710fcf0656f65533ee0bfc2188ba8d46c0dab102)   •   [Final commit](https://github.com/corneym/DDS/commit/710fcf0656f65533ee0bfc2188ba8d46c0dab102)   •   [Investigation](https://github.com/corneym/DDS/issues/1)

## How the benchmark works

Each deal produces a double dummy table of 20 trick counts, one for each combination of five strains and four declarers. Solving 1,280 deals therefore produces 25,600 values per trial.

### Repeatable inputs and timing

The benchmark uses seeds **20261218 through 20261222**. For each seed, it starts a fresh `std::mt19937`, shuffles a 52-card deck with `std::shuffle` and assigns 13 cards to each hand. The first deal warms the solver. Subsequent deals form the measured dataset. Keep the same C++ library for identical shuffle results.

The program checks the backend and configured thread count. It rotates test order across seeds and repeats and alternates the first DLL in paired tests. A steady clock surrounds each table calculation. The trial sums those intervals. Loading, generation, warm-up, input preparation, validation and CSV writes are outside the timer.

### Eight datasets in the evidence bundle

| Set | Backend | Variable | Deals / trial | Trials |
| --- | --- | --- | ---: | ---: |
| 01 | Windows + STL | Threads, batch 32 | 320 | 300 |
| 02 | Windows + STL | Batches 8 to 40 | 320 | 150 |
| 03–06 | Windows | Batches 32 to 320 | 320 | 4 × 75 |
| 07 | Windows | Batches 32 to 1,280 | 1,280 | 75 |
| 08 | Windows | Threads, batch 1,280 | 1,280 | 150 |

### Calculate the reported rate

For each configuration, take the median of three elapsed times for each seed. Sum those five medians, then divide the combined number of deals by that time. This gives each deal equal weight. Averaging the individual deals/s values would give a different result.

> **Worked example, set 08.** The five medians at 32 threads sum to 53.0971647 seconds. The rate is 6,400 ÷ 53.0971647 = **120.533743 deals/s**. Speed-up is the rate divided by the one-thread rate in the same sweep.

### What a pass establishes

The driver marks results uncalculated, checks for values from 0 to 13 and compares later tables with the first result for each seed. This detects disagreements between configurations. An independent reference file provides a stronger check on the actual trick counts.

The CSV files contain durations and settings. Recalculation verifies the reported statistics. It cannot independently reconstruct the original trick tables.

## How throughput scales with threads

The first sweep used batches of 32. Both threading backends reached their highest measured rates at 32 threads. Windows led STL by just 1.21% there. The later Windows sweep used one batch of 1,280, giving the workers a longer queue of boards.

**Set 08  /  Windows deals per second by configured thread count**

```mermaid
xychart-beta
    x-axis ["1", "2", "4", "8", "12", "16", "20", "24", "28", "32"]
    y-axis "Deals/s" 0 --> 140
    line [7.660, 14.934, 29.441, 51.570, 65.893, 79.350, 87.840, 100.196, 110.518, 120.534]
```

| Threads | Win / 32 | STL / 32 | Win / 1,280 | Speed-up | Efficiency |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 7.67 | 7.63 | 7.66 | 1.00× | 100.0% |
| 2 | 14.86 | 14.74 | 14.93 | 1.95× | 97.5% |
| 4 | 27.77 | 27.57 | 29.44 | 3.84× | 96.1% |
| 8 | 46.47 | 46.49 | 51.57 | 6.73× | 84.2% |
| 12 | 55.83 | 55.79 | 65.89 | 8.60× | 71.7% |
| 16 | 62.07 | 62.15 | 79.35 | 10.36× | 64.7% |
| 20 | 64.81 | 63.43 | 87.84 | 11.47× | 57.3% |
| 24 | 65.30 | 63.78 | 100.20 | 13.08× | 54.5% |
| 28 | 67.14 | 66.49 | 110.52 | 14.43× | 51.5% |
| 32 | 69.40 | 68.57 | 120.53 | 15.74× | 49.2% |

Rate columns are deals/s. The number after the slash is deals per call. Speed-up and efficiency use set 08 only. Efficiency is speed-up divided by thread count, a measure of scaling rather than CPU utilisation.

### What the last four threads contributed

Throughput rose from 110.52 to 120.53 deals/s between 28 and 32 threads, a 9.06% gain. At 32 threads the measured speed-up was 15.74×, or 49.2% of ideal linear scaling. No counts above 32 were tested.

Different trial sizes, binaries and run conditions separate the two sweeps. Set 07 on the next page isolates batch size with the trial size held constant. CPU graphs alone cannot identify why scaling falls short of linear.

## Where larger batches help

Set 07 held each trial at 1,280 deals and 32 threads. The largest gain came from cutting 40 calls to eight.

| Batch | Calls / trial | Sum of medians (s) | Deals/s | Gain vs 32 |
| --- | ---: | ---: | ---: | ---: |
| 32 | 40 | 92.280 | 69.35 | Baseline |
| 160 | 8 | 62.039 | 103.16 | +48.74% |
| 320 | 4 | 58.304 | 109.77 | +58.27% |
| 640 | 2 | 56.647 | 112.98 | +62.90% |
| 1,280 | 1 | 55.660 | 114.98 | +65.79% |

> **640 or 1,280?** One call beat two 640-deal calls in 14 of 15 matched trials and four 320-deal calls in all 15. A batch of 640 delivers 98.26% of the peak rate if waiting for 1,280 would delay a job.

### Earlier experiments with 320 deals per trial

From 8 to 40 deals per call in set 02, Windows rose from 35.48 to 70.96 deals/s and STL from 35.76 to 70.66. Both peaked at the original 40-table limit.

| Batch | Set 03 | Set 04 | Set 05 | Set 06 | Mean rate |
| --- | ---: | ---: | ---: | ---: | ---: |
| 32 | 70.16 | 70.45 | 68.11 | 70.24 | 69.74 |
| 40 | 75.54 | 76.40 | 73.36 | 75.69 | 75.25 |
| 80 | 91.82 | 92.82 | 90.02 | 92.02 | 91.67 |
| 160 | 105.00 | 106.19 | 104.33 | 104.96 | 105.12 |
| 320 | 113.69 | 114.45 | 112.91 | 113.81 | 113.72 |

Rates are deals/s at 32 threads. The mean is across four sweeps. A batch of 320 led every time.

### Variation across seeds in set 08

| Seed | Minimum (s) | Median (s) | Maximum (s) | Median deals/s |
| --- | ---: | ---: | ---: | ---: |
| 20261218 | 10.831 | 11.161 | 11.456 | 114.68 |
| 20261219 | 9.842 | 9.905 | 9.967 | 129.22 |
| 20261220 | 11.169 | 11.181 | 11.361 | 114.48 |
| 20261221 | 10.436 | 10.487 | 10.509 | 122.05 |
| 20261222 | 10.329 | 10.362 | 10.573 | 123.53 |

Each row covers three runs at 32 threads and 1,280 deals per call. The five seeds are reused across runs, so the 15 timings do not represent 15 independent deal samples.

## Why a single deal can delay a batch

For seed 20261218 in set 07, call 14 covered deals 417 to 448. Its median time was **2.522 seconds**, compared with 0.407 seconds for the median of all 40 call medians. The slowest call took 6.2 times as long as a typical call.

**One-thread diagnostic  /  median full-table time in ms by deal number**

```mermaid
xychart-beta
    x-axis ["417", "418", "419", "420", "421", "422", "423", "424", "425", "426", "427", "428", "429", "430", "431", "432", "433", "434", "435", "436", "437", "438", "439", "440", "441", "442", "443", "444", "445", "446", "447", "448"]
    y-axis "Milliseconds" 0 --> 3000
    bar [186.443, 2753.703, 255.410, 65.609, 27.516, 1219.183, 72.930, 230.247, 141.335, 99.604, 23.701, 141.216, 68.695, 47.573, 105.361, 32.957, 218.298, 55.260, 389.082, 85.714, 60.219, 11.063, 129.426, 15.471, 21.710, 932.301, 164.333, 151.864, 199.771, 118.388, 112.910, 129.037]
```

The diagnostic runs one thread and takes three measurements per full table and per filtered strain. Highlighted deals 418, 422 and 442 were the three slowest. The median of the 32 full-table medians was 115.649 ms.

### Deal 418 took nearly 24 times the group median

| Calculation | North | East | South | West | Median (ms) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Spades | 4 | 8 | 4 | 8 | 129.295 |
| Hearts | 9 | 4 | 9 | 4 | 63.520 |
| Diamonds | 9 | 4 | 9 | 4 | 85.696 |
| Clubs | 8 | 5 | 8 | 5 | 203.028 |
| No trumps | 7 | 6 | 7 | 6 | 2,310.082 |
| Full table | – | – | – | – | 2,753.703 |

Each declarer column is the number of tricks available. All filtered trick counts for the 32 deals agreed with the corresponding full tables. Filtered and full times were measured separately, so adding the filtered times need not reproduce the full-table time.

> **Interpretation.** A call waits for its last board. A larger queue lets other workers tackle more boards while a difficult one finishes. The observed spread is consistent with this explanation. These measurements do not isolate scheduling overhead, cache behaviour or CPU frequency.

The one-thread diagnostic and 32-thread call trace answer different questions. The 2.754-second full-table timing for deal 418 cannot be subtracted from the 2.522-second parallel batch timing.

## Changes to the native solver and tools

The report pins the published source to [corneym/DDS](https://github.com/corneym/DDS) on `master`. The revision links below identify the source changes. The measurements span multiple builds, and the CSV files do not record a commit ID for every run.

| Commit | Change |
| --- | --- |
| [28c65ec](https://github.com/corneym/DDS/commit/28c65ec81e7259f37c488af007f3df1be8b93dbe) | Added the Eclipse build, DDSInfo, DDSLibrary and benchmark driver. |
| [cc701f5](https://github.com/corneym/DDS/commit/cc701f586a3424327aa714af95c1b65c54512a0e) | Extended binary table calls, configuration and timing support. |
| [b8b7cc2](https://github.com/corneym/DDS/commit/b8b7cc2d60385b99d1b26c4a218abb60d2b953cf) | Extended benchmarking and result comparisons. |
| [f56311d](https://github.com/corneym/DDS/commit/f56311d76355936fd4103260175d6961596a4e5f) | Raised capacity to 80, linked board and scheduler limits and built the DLL. |
| [81b2b12](https://github.com/corneym/DDS/commit/81b2b12caa12f8797e776dbcc5af1e797753aa36) | Reworked benchmark storage and tested varying batch sizes. |
| [e69e49d](https://github.com/corneym/DDS/commit/e69e49d3ae4e3d024de97568341d94d79d1cd74d) | Added the 320-deal sweep and revised table calculation storage. |
| [95dfea1](https://github.com/corneym/DDS/commit/95dfea1bf500435900c4b66fef75f32282270ece) | Revised table buffers, validation and the benchmark’s par handling. |
| [0bcf243](https://github.com/corneym/DDS/commit/0bcf243407852249967497c6ecda06e7c24ff6e5) | Separated generated deals from reusable DLL work buffers. |
| [2eb2159](https://github.com/corneym/DDS/commit/2eb2159ccf49c03225786adb2305e5caab1d5354) | Raised the table capacity and benchmark dataset to 1,280. |
| [a846490](https://github.com/corneym/DDS/commit/a8464908338975011e64c817fc344c945c7862cc) | Used a full batch per trial and added individual deal inspection. |
| [710fcf0](https://github.com/corneym/DDS/commit/710fcf0656f65533ee0bfc2188ba8d46c0dab102) | Moved both PBN conversion workspaces to the heap and checked counts. |

### Three quantities govern different limits

**Capacity.** In `include/dll.h`, MAXNOOFTABLES progressed from 40 through 80 and 320 to 1,280. MAXNOOFBOARDS is MAXNOOFTABLES × DDS_STRAINS, giving 6,400 board–strain jobs for 1,280 complete deals. Scheduler.h derives HASH_MAX from the board limit.

**Dataset.** In `examples/DDSBenchmark.cpp`, dealsPerTrial fixes the number of generated deals. The default batchSize equals dealsPerTrial, and batchesPerTrial is their quotient. The batch sweep overrides the number submitted per call while retaining the same deals.

**Workspace.** The driver stores active deals, allocates native input and output buffers once per trial and reuses them. CalcDDtable and CalcAllTables use a heap workspace. CalcAllTablesPBN validates its conversion count and allocates the binary deals on the heap.

DDSLibrary loads a named DLL and resolves the information, thread and table functions. It passes mode −1 and a null par pointer. Par remains available in DDS. A future par-enabled caller must provide output storage and select the appropriate vulnerability mode.

### How the investigation began

On 18 December the reference DLL took 4.020940 seconds for 32 deals. The STL build took 4.048370 seconds with one thread and 0.344732 seconds with 32. That 11.74× gain was measured on a single seed. The later sweeps widened the comparison to five seeds, ten thread counts and both backends.

## Keeping large buffers off the stack

The Windows benchmark executable reported a **2,097,152-byte stack reserve** and a 4,096-byte initial commit. The reserve is the relevant comparison for large local variables. Other callers, including Java threads, can have different stack sizes.

| Storage at 1,280 tables | Bytes | Purpose |
| --- | ---: | --- |
| boards | 691,204 | Binary board conversion |
| playTracesBin | 2,688,004 | Converted play sequences |
| solvedBoards | 1,382,404 | Per-board output |
| ddTableDeals | 409,604 | Binary table input |
| ddTableDealsPBN | 512,004 | PBN table input |
| ddTablesRes | 512,004 | Table output |
| allParResults | 368,640 | Optional par output |

Sizes follow the published header with 4-byte integers. The table workspace combines boards and solvedBoards, or 2,073,608 bytes. That leaves only 23,544 bytes of a 2 MiB stack for everything else if held locally. The play workspace would require 3,379,208 bytes.

### Compiler estimates for each function’s own stack frame

| PBN entry point | Before (bytes) | After (bytes) |
| --- | ---: | ---: |
| AnalyseAllPlaysPBN | 3,379,296 | 80 |
| SolveAllBoards | 691,280 | 64 |

Linux GCC 14.2 with C++20, `-O3` and `-fstack-usage` supplied these estimates. They exclude called functions, heap use and per-thread solver memory. Moving storage to the heap reduces stack pressure without eliminating the need for that memory.

Both routines validate counts before conversion, use non-throwing allocation and release storage automatically on return. SolveAllChunks and SolveAllChunksPBN delegate to SolveAllBoards. Example programs also need safe storage for their own input and result buffers.

### Java FFM compatibility

The final heap changes preserve the exported signatures. The earlier capacity increase changes public structures. The reviewed BridgeSuite layout reserves 40 entries for each PBN input and output array. Both full native structures now reserve 6,400 entries, even though a five-strain call accepts at most 1,280 deals.

Before deploying to Java, verify sizes, offsets and library selection. In [DDSEngine.java](https://github.com/corneym/BridgeSuite/blob/70f2762c8e1825dd9c1892762126071eaf9d06d1/bridge/src/net/decanoic/cardgames/bridge/dds/DDSEngine.java), map DDSInfo character arrays to bytes and allow two padding bytes after versionString. Check threading at byte 44 and noOfThreads at 48. Java integration and par scoring were outside these tests.

## Rebuild and run on Windows

Use a 64-bit Windows machine with Git Bash, MSYS2 UCRT64 GCC/G++ and mingw32-make. The recorded toolchain used GCC 16.2.0, GNU Make 4.4.1 and C++20. The build expects C:/msys64/ucrt64/bin. Eclipse CDT can use the same Makefile.eclipse targets.

> **Before building**, preserve working binaries and diagnostics. The commands below use a new checkout and a fresh results directory. Use a vacant checkout path and an account with repository access. Run each block in the same Git Bash session. Stop on an error.

### 1   Pin the revision and build the solver and tools

```bash
git clone https://github.com/corneym/DDS.git D:/git/DDS-replay
cd D:/git/DDS-replay
git switch --detach 710fcf0656f65533ee0bfc2188ba8d46c0dab102
git rev-parse HEAD
export PATH="/c/msys64/ucrt64/bin:$PATH"
g++ --version
mingw32-make --version
mingw32-make -f Makefile.eclipse check
mingw32-make -f Makefile.eclipse all
sha256sum build/dds.dll build/DDSBenchmark.exe build/DDSInfo.exe
```

The solver uses `-O3 -DDDS_THREADS_WINAPI`. The check target syntax-checks the examples. The all target builds the DLL and both executables. Keep the DLL, headers and driver from the same revision. Older DLLs have different capacities.

### 2   Check the DLL, then run the two experiments

```bash
dll="$(pwd -W)/build/dds.dll"
mkdir -p /d/dev/temp
out=$(mktemp -d /d/dev/temp/DDS-replay.XXXXXXXX)
echo "$out"
./build/DDSInfo.exe "$dll"
./build/DDSBenchmark.exe "$dll"
./build/DDSBenchmark.exe batch "$out" "$dll"
./build/DDSBenchmark.exe timing "$out" "$dll"
./build/DDSBenchmark.exe inspect "$dll" > "$out/inspection.txt"
```

Pass the absolute DLL path explicitly. The tools otherwise default to the older lib directory. Check for threading code 1 and support for 32 threads. The single run should show seed 20261218, one batch, 1,280 deals and 25,600 valid trick counts.

Expect 75 batch trials and 150 thread trials. Use the printed run directories for timings.csv and summary.csv. Batch mode also writes calls.csv under DDS-batches. Inspect the saved diagnostic for the final PASS line. These commands repeat the expanded design. For comparison, record CPU model, logical processors, power mode and competing workloads.

## Check results and preserve the evidence

### 1   Run the PBN checks

Extract the companion ZIP under D:/dev/temp so that D:/dev/temp/DDS-evidence contains check-pbn.sh. From the new checkout, run the following command in Git Bash.

```bash
bash /d/dev/temp/DDS-evidence/check-pbn.sh
```

The script builds temporary versions of the published examples with their large caller buffers in static storage. Expect three OK lines each for AnalyseAllPlaysPBN and SolveAllBoards. If a comparison fails, retain the DLL, seed or reference hand, settings, output and diagnostics before making changes.

### 2   Recalculate the eight timing summaries

```bash
cd /d/dev/temp/DDS-evidence
sha256sum -c SHA256SUMS
python recalculate.py
```

Use Python 3.9 or later. The standard-library script checks 975 trial rows, grouping by backend, setting and seed. It checks medians, rates and the available per-call sums. To audit a fresh run, pass its timestamped directory as an argument. The historical datasets are included because the final driver uses a different workload from the early experiments.

### 3   Keep validation records separate from performance

The [18 December baseline](https://github.com/corneym/DDS/issues/1#issuecomment-7970758765) reported 640 matching counts per 32 deals over nine runs. Later 320-deal reference checks passed all five trials with 6,400 matches each. Two recorded medians were 2.842177 and 2.842284 seconds. The old 320-deal CSV cannot validate the whole 1,280-deal dataset.

Windows passed all six PBN hand comparisons before final formatting. The published files were independently compiled under Linux with a 2 MiB stack limit for the tests. Both functions passed again, as did the two SolveAllBoards aliases and selected invalid-input checks. The compiled code sections matched the previously tested edits.

### Historical binary fingerprints  /  SHA-256

The recorded build and archive hashes matched for each file below. The 1,280 archive predates the final PBN commit. No Windows binary hash was supplied for that commit.

```text
DDS-320-20261227.If0EdQ2N
dds.dll          90b881a386fbe7a001c5937209568bf9c98554427d79a1b08b08469b1616228b
DDSBenchmark.exe 16fe1d8eea0521b40ca9971548d57fcf0b313148fdcd53c2d853bc5a758673ac

DDS-1280-20261227.FaKdypl4
dds.dll          4d0ec043b6e22821baa5a39d3794e2b3bd59ebbc4433ecb572098c7b04a8f87f
DDSBenchmark.exe 51c3b0174b1fa2a0cc1ce94f7ef25a4de14b1d612effa632e7ee038cf5f11da7
DDSInfo.exe      bae5af2f692220a094a265281e9ae9748263b3e87adfa7a73be755e492b10fc5
```
