# DistributedLogEngine

DistributedLogEngine is a C++17 log processing engine for parsing large log files in single-threaded, multi-threaded, buffered, and distributed-style execution modes.

The project uses producer-consumer batching, local worker metrics, direct string parsing, and chunk-level aggregation to keep the parsing path predictable and dependency-free.

## Project Overview

Large log files are common in backend systems, observability pipelines, debugging workflows, and incident analysis. DistributedLogEngine demonstrates how a log parser can process high-volume text data while keeping the architecture simple enough to build, test, benchmark, and extend.

The engine supports baseline single-threaded parsing, multi-threaded parsing with worker threads, buffered batch processing, benchmark comparisons, search filters, time-window aggregation, and a local distributed-style coordinator mode.

## Architecture

### Threaded and Buffered Processing

```text
File Reader
    |
    v
Batch Queue
    |
    v
Worker Threads
    |
    v
Local Metrics
    |
    v
Metrics Aggregator
    |
    v
Final Report
```

### Distributed-Style Simulation

```text
Coordinator
    |
    v
File Splitter
    |
    v
Chunk Workers
    |
    v
JSON Results
    |
    v
Metrics Aggregator
```

The coordinator mode splits a source file by line count, processes each chunk through worker tasks, writes JSON-like result files, and merges the results into a final report. This keeps the behavior cross-platform without requiring Docker, external services, or OS-specific process management.

## Features

* Single-threaded parser for baseline measurement
* Multi-threaded parser using `std::thread`
* Buffered batch parser with configurable batch sizes
* Producer-consumer design with a thread-safe blocking queue
* Configurable worker threads, chunks, and batch size
* Log level aggregation for `INFO`, `WARN`, `ERROR`, and `DEBUG`
* User ID, action, and IP extraction without regex in the hot path
* Unique user counting and action/IP frequency maps
* Benchmark mode with latency and throughput calculations
* Error-pattern detection for top `ERROR` actions and `ERROR` IP addresses
* Minute and hour time-window aggregation
* Search and filter options for level, action, and user ID
* Approximate max batch memory reporting
* Split, worker, and coordinator modes for distributed-style chunk processing
* JSON-like metrics serialization using only the C++ standard library
* CTest-compatible unit tests for parser, metrics, CLI, threaded, and coordinator paths
* Python scripts for synthetic log generation and benchmark automation
* Local browser console for running common engine commands

## Tech Stack

* C++17
* CMake 3.10+
* C++ Standard Library
* Python 3 Standard Library
* CTest
* HTML, CSS, and JavaScript for the local frontend

## Project Structure

```text
DistributedLogEngine/
|-- CMakeLists.txt
|-- README.md
|-- .gitignore
|-- data/
|   `-- sample.log
|-- include/
|   |-- BlockingQueue.h
|   |-- FileReader.h
|   |-- LogParser.h
|   |-- Metrics.h
|   |-- ThreadPool.h
|   |-- Benchmark.h
|   |-- JsonUtils.h
|   `-- CliOptions.h
|-- src/
|   |-- main.cpp
|   |-- FileReader.cpp
|   |-- LogParser.cpp
|   |-- Metrics.cpp
|   |-- ThreadPool.cpp
|   |-- Benchmark.cpp
|   |-- JsonUtils.cpp
|   `-- CliOptions.cpp
|-- scripts/
|   |-- generate_logs.py
|   |-- run_benchmarks.py
|   `-- serve_frontend.py
|-- frontend/
|   |-- index.html
|   |-- styles.css
|   `-- app.js
|-- docs/
|   `-- distributed_tcp_design.md
|-- benchmarks/
|   `-- benchmark_results.md
`-- tests/
    |-- unit_tests.cpp
    `-- sample_validation.log
```

## Build

```bash
cmake -S . -B build
cmake --build build --config Release
```

If CMake is not available in a normal Windows terminal, use a Visual Studio Developer PowerShell or Developer Command Prompt.

A Visual Studio Build Tools CMake path may look like this:

```powershell
& "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" -S . -B build
& "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" --build build --config Release
```

On Linux or macOS, the executable is usually:

```bash
./build/DistributedLogEngine
```

On Windows with a multi-config generator, the executable is usually:

```powershell
.\build\Release\DistributedLogEngine.exe
```

## Run Tests

The project includes standard-library C++ unit tests wired into CTest.

```bash
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build --build-config Release --output-on-failure
```

The tests cover log parsing, CLI validation, metrics JSON round-tripping, filters, threaded processing, and coordinator output generation.

## Run the Engine

Single-threaded mode:

```bash
./build/DistributedLogEngine --mode single --file data/sample.log
```

Threaded mode:

```bash
./build/DistributedLogEngine --mode threaded --file data/sample.log --threads 4
```

Buffered mode:

```bash
./build/DistributedLogEngine --mode buffered --file data/sample.log --threads 4 --batch-size 10000
```

## Log Format

Input files should contain one log event per line in this format:

```text
YYYY-MM-DD HH:MM:SS LEVEL user_id=ID action=ACTION ip=IPv4
```

Example:

```text
2026-06-03 10:15:30 ERROR user_id=492 action=payment_failed ip=10.0.0.6
```

Supported levels are:

* `INFO`
* `WARN`
* `ERROR`
* `DEBUG`

Malformed lines are counted separately when no filters are active.

## Search and Observability Options

Filter by log level:

```bash
./build/DistributedLogEngine --mode buffered --file data/large.log --threads 4 --batch-size 2000 --filter-level ERROR
```

Filter by level and action:

```bash
./build/DistributedLogEngine --mode buffered --file data/large.log --threads 4 --batch-size 2000 --filter-level ERROR --filter-action payment_failed
```

Filter by user ID:

```bash
./build/DistributedLogEngine --mode single --file data/sample.log --filter-user 492
```

Use minute-level time aggregation:

```bash
./build/DistributedLogEngine --mode single --file data/sample.log --time-window minute
```

Use hour-level time aggregation:

```bash
./build/DistributedLogEngine --mode single --file data/sample.log --time-window hour
```

Disable time-window aggregation:

```bash
./build/DistributedLogEngine --mode single --file data/sample.log --time-window none
```

Normal summaries include:

* Top `ERROR` actions
* Top `ERROR` IPs
* Top time windows by volume
* Approximate max batch memory
* Max batch lines

## Web Frontend

DistributedLogEngine includes a local browser console for running common engine commands without typing each command manually.

The frontend uses plain HTML, CSS, JavaScript, and a Python standard-library server that launches the compiled executable with safe subprocess arguments.

Build the C++ executable first:

```bash
cmake -S . -B build
cmake --build build --config Release
```

Start the frontend server:

```bash
python scripts/serve_frontend.py
```

Open the local browser console:

```text
http://127.0.0.1:8080
```

From the browser console, users can:

* Run single, threaded, buffered, benchmark, split, and coordinator modes
* Generate a 100,000-line synthetic log file
* Filter by log level, action, or user ID
* Switch time-window aggregation between minute, hour, and none
* View parsed metrics from the latest run
* Read the latest benchmark markdown output

## Validation File

The validation file has 10 valid lines and 1 malformed line.

Run:

```bash
./build/DistributedLogEngine --mode single --file tests/sample_validation.log
```

Expected counts:

```text
INFO: 3
WARN: 2
ERROR: 3
DEBUG: 2
Malformed lines: 1
```

## Generate Logs

Generate a large synthetic log file:

```bash
python scripts/generate_logs.py --lines 1000000 --output data/large.log
```

The generator creates the output directory if needed and prints progress every 100,000 lines.

## Benchmark

Run benchmark mode directly:

```bash
./build/DistributedLogEngine --mode benchmark --file data/large.log --threads 8 --batch-size 10000
```

Or use the helper script:

```bash
python scripts/run_benchmarks.py --lines 100000 --threads 8 --batch-size 10000
```

Benchmark mode runs:

* Single-threaded baseline
* Threaded mode using smaller 100-line batches
* Buffered mode using the configured batch size

It prints a table and writes measured results to:

```text
benchmarks/benchmark_results.md
```

Benchmark mode calculates:

```text
Latency reduction from single-threaded to threaded mode:
(singleTime - threadedTime) / singleTime * 100

Throughput improvement from threaded to buffered mode:
(bufferedThroughput - threadedThroughput) / threadedThroughput * 100
```

## Distributed Simulation

Split a file into chunks:

```bash
./build/DistributedLogEngine --mode split --file data/large.log --chunks 4 --output chunks
```

Process one chunk as a worker:

```bash
./build/DistributedLogEngine --mode worker --file chunks/chunk_0.log --result results/result_0.json
```

Run the coordinator:

```bash
./build/DistributedLogEngine --mode coordinator --file data/large.log --chunks 4 --output distributed_results
```

Coordinator mode writes chunk files and result files under the output directory, then merges all metrics into one final report.

## Real TCP Distributed Roadmap

The current project keeps networking dependency-free and uses a local coordinator simulation. A real TCP coordinator and worker version is documented in `docs/distributed_tcp_design.md`.

Planned TCP architecture:

```text
Coordinator TCP Server
    |
    v
Worker TCP Clients
    |
    v
Task Assignment Over Sockets
    |
    v
Metrics Returned Over TCP
    |
    v
Coordinator Aggregation
```

C++17 does not include sockets in the standard library, so a portable TCP version would require guarded Winsock/POSIX socket code or a networking library such as Asio if external dependencies are allowed.

## Example Output

```text
Mode: buffered
File: data/large.log
Threads: 8
Batch size: 10000

Total lines: 1000000
Valid lines: 999998
Malformed lines: 2
INFO: 650000
WARN: 150000
ERROR: 100000
DEBUG: 99998
Unique users: 75000
Processing time: 1.420000 seconds
Throughput: 704225 lines/sec
```

The numbers above are example output only. Actual results depend on input size, machine specs, compiler, operating system, and build configuration.

## Performance Approach

DistributedLogEngine avoids regex in the main parser and extracts fields using direct string scans. Threaded and buffered modes process multiple lines per queue item, move batches into the queue, and let each worker update local metrics without per-line locking.

Metrics are merged once after processing finishes. This keeps the hot path simple while still supporting useful observability summaries such as log level counts, unique users, top actions, top IPs, malformed line counts, and time-window aggregation.

## Future Improvements

* Add memory-mapped file support behind a portable abstraction
* Add percentile latency reporting per batch
* Add CSV export for benchmark results
* Add fuzz tests for malformed log parsing
* Add optional process-based worker launching for platforms where it is practical

## Conclusion

DistributedLogEngine demonstrates high-throughput log parsing in C++17 using single-threaded, multi-threaded, buffered, and distributed-style execution modes. It focuses on predictable parsing, local worker aggregation, benchmarkable performance, and dependency-free design.
