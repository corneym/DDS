# Double Dummy Solver · corneym/DDS

**corneym/DDS is an independently maintained derivative of** [DDS 2.9.0](https://github.com/dds-bridge/dds/tree/v2.9.0)
(August 2018). Bo Haglund and Soren Hein developed the
[upstream solver](https://github.com/dds-bridge/dds), distributed under the
[Apache Licence 2.0](LICENSE). This distribution is separate from the
official project. No endorsement by the original authors is implied.

> Modified in the corneym/DDS distribution. This README adds build instructions,
> compatibility guidance and benchmark results.

Malcolm Corney’s changes support bulk double-dummy analysis on Windows.
For each bridge deal, DDS calculates the tricks available to each of four
declarers in five strains.

## Batch capacity and compatibility

- A single call to `CalcAllTables` can process **1,280 complete deals**.
  `MAXNOOFBOARDS` is `MAXNOOFTABLES * DDS_STRAINS`, giving 6,400 board–strain
  combinations. The scheduler uses the same board limit.
- Table calculations and batch conversions from Portable Bridge Notation
  (PBN) use heap storage for large workspaces to reduce stack usage.
  The PBN routines check input counts before conversion.

**Rebuild callers and update language bindings before switching DLLs.**
The exported signatures are unchanged, but larger fixed arrays change the
sizes and offsets of public structures such as `boards`. Use the matching
[header](include/dll.h) and DLL together. Verify buffer sizes and field offsets
even for small batches. Allocate large caller buffers off the stack.

## Build on Windows

The Eclipse CDT project uses MSYS2 UCRT64 GCC, C++20 and the Windows API
threading backend (`DDS_THREADS_WINAPI`). From the repository root in Git Bash
with UCRT64 on your path, run the [Eclipse makefile](Makefile.eclipse) directly.

```bash
mingw32-make -f Makefile.eclipse check
mingw32-make -f Makefile.eclipse all
dll="$(pwd -W)/build/dds.dll"
./build/DDSInfo.exe "$dll"
```

`check` syntax-checks the tools. `all` builds the DLL and both executables.
`DDSInfo` reports the loaded DLL’s configuration. Both tools use
`DDSLibrary` to load the specified DLL and resolve its exported functions.

For other platforms, see [INSTALL](INSTALL). The current solver uses C++17
structured bindings. Older makefiles that select C++11 need a newer language
standard, such as C++20.

## Windows benchmarks

Across eight datasets, five random seeds produced **975 timed trials** and
**528,000 deal evaluations**, including repeated inputs. The two expanded
experiments each used 1,280 deals per trial with the Windows API backend.

| Experiment | Fixed setting | Best tested setting | Throughput | Gain within experiment |
| --- | --- | --- | ---: | --- |
| Thread count (set 08) | 1,280 deals per call | 32 threads | 120.53 deals/s | 15.74× the one-thread rate |
| Batch size (set 07) | 32 threads | 1,280 deals per call | 114.98 deals/s | 65.79% above 32 deals per call |

These rates apply to the tested workstation and builds. The runs timed binary
table calculations before the final PBN changes. Compare settings within each
experiment. The tests stopped at 32 threads and 1,280 deals per call.

To repeat the expanded experiments, run these commands in the same shell
on a machine that supports 32 threads.

```bash
out=$(mktemp -d)
./build/DDSBenchmark.exe batch "$out" "$dll"
./build/DDSBenchmark.exe timing "$out" "$dll"
```

Keep the same C++ standard library to reproduce the seeded shuffles.
`DDSBenchmark` excludes warm-up and validation from timing, checks trick counts
against the range 0–13 and compares tables with the first run for each seed.
The archived `recalculate.py` verifies rates from per-seed median timings.
The timings alone cannot establish the correctness of the trick counts.

[Benchmark report](doc/benchmarks/2026-12-27/DDS-Benchmark-Report-2026-12-27.md)
· [PDF](doc/benchmarks/2026-12-27/DDS-Benchmark-Report-2026-12-27.pdf)
· [Evidence and verification scripts (ZIP)](doc/benchmarks/2026-12-27/DDS-evidence-2026-12-27.zip)

## Original DDS 2.9.0 documentation

The following README is reproduced verbatim. Its platform guidance, release
status and bug-reporting contacts refer to the original release. The historical
home page may be unavailable.

<details open>
<summary>Upstream README, credits and acknowledgements</summary>

Introduction
============
DDS is a double-dummy solver of bridge hands.  It is provided as a Windows DLL and as C++ source code suitable for a number of operating systems.  It supports single-threading and multi-threading  for improved performance.

DDS offers a wide range of functions, including par-score calculations.

Please refer to the [home page](http://privat.bahnhof.se/wb758135) for details.

The current version is DDS 2.9.0, released in August 2018 and licensed under the Apache 2.0 license in the LICENSE FILE.

Release notes are in the ChangeLog file.

(c) Bo Haglund 2006-2014, (c) Bo Haglund / Soren Hein 2014-2018.


Credits
=======
Many people have generously contributed ideas, code and time to make DDS a great program.  While leaving out many people, we thank the following here.

The code in Par.cpp for calculating par scores and contracts is based on Matthew Kidd's perl code for ACBLmerge.  He has kindly given permission to include a C++ adaptation in DDS.

Alex Martelli cleaned up and ported code to Linux and to Mac OS X in 2006.  The code grew a bit outdated over time, and in 2014 Matthew Kidd contributed updates.

Brian Dickens found bugs in v2.7 and encouraged us to look at GitHub.  He also set up the entire historical archive and supervised our first baby steps on GitHub.

Foppe Hemminga maintains DDS on ArchLinux.  He also contributed a version of the documentation file completely in .md mark-up language.

Pierre Cossard contributed the code for multi-threading on the Mac using GDS.

Soren Hein made a number of contributions before becoming a co-author starting with v2.8 in 2014.


Overview
========

The distribution consists of the following directories.

* **src**, the source code for the library.
* **include**, where the public interface of the library is specified.
* **lib**, the place where the library file is "installed" for test purposes.
* **doc**, where the library interface is documented and the algorithms behind DDS are explained at a high level.
* **hands**, a repository for input files to the test programs.
* **test**, a test program.
* **examples**, some minimal programs showing how to interface in practice with a number of library functions.

There is a parallel distribution, [**ddd**](https://github.com/dds-bridge/ddd).  It consisting of an old driver program for DDS contributed under the GPL (not under the Apache license) by Flip Cronje, and updated by us to support the multi-threaded library file.

If you install ddd manually, put it in a directory parallel to these directories (src etc.) and then read the README file in that directory.  If you use GitHub, then dds is a sub-module.


Supported systems
=================
The DLLs work out of the box on Windows systems.  There is a single-threaded version for old Windows versions, and there is a multi-threaded version that works on all modern Windows systems.  This is the one you should use if in doubt.  

The distributed Windows DLL uses Windows multi-threading.  The code compiles on windows (see INSTALL) with at least:

* Visual C++ 2010 Express editions or later.
* The TDM-GCC/Mingw port of g++.
* g++ on Cygwin.

We have also compiled the code and/or had help from other contributors on the following systems.

* Linux Ubuntu with g++ and with OpenMP multi-threading.
* Mac OS 10.9 with g++ and with OpenMP multi-threading.  Also with clang without multi-threading.  Also with GCD multi-threading compiling with LLVM.

Here the libraries are `.a` files, not DLLs.  There are also Makefiles for shared libraries available.

Note that Apple stopped using g++ in Xcode a while back, DDS does compile using the clang compiler, but since DDS does not support pthreads multi-threading, DDS becomes single-threaded.  To get OpenMP multi-threading you need to use the Homebrew installer and do:

    brew reinstall gcc --without-multilib

The `without-multilib` is important because you won't get OpenMP otherwise, and that's the whole point.  *(Thanks to Matthew Kidd for these instructions.)*

Thanks for Pierre Cossard's contribution, the Mac port now also supports GCD multi-threading with LLVM.

There's an example .Net wrapper on https://github.com/anorsich/dds.net (not supported by us).

Usage
=====

DDS tries to figure out the available number of cores and the available memory.  Based on this, DDS calculates a reasonable number of threads to use.  The user can override this by calling the `SetMaxThreads()` or the `SetResources()` function.  In principle these functions can be called multiple times, but there is overhead associated with this, so only call it at the beginning of your program unless you really want to change the number of threads dynamically.

DDS on Windows calls SetMaxThreads itself when it is attached to a process, so you don't have to.  On Unix-like systems we use an equivalent mechanism, but we have had a report that this does not always happen in the right order of things, so you may want to call SetMaxThreads explicitly.

Docs
====
The DDS library interface is documented. You find the docs, including a Markdown version which you can read online, in the /doc folder.  The Markdown version has not been updated since v2.8.4.

Bugs
====
Version 2.9.0 has no known bugs.

Please report bugs to bo.haglund@bahnhof.se and soren.hein@gmail.com.

</details>
