# Distributed TCP Roadmap

The current coordinator mode is a distributed-style simulation: it splits an input file into chunks, runs worker tasks locally, writes JSON-like metrics files, and merges the results.

A real TCP version is a strong next step, but C++17 does not include sockets in the standard library. A production-quality cross-platform implementation should use one of these approaches:

- Platform sockets guarded by compile-time branches:
  - Windows: Winsock2
  - Linux/macOS: POSIX sockets
- A networking library such as Boost.Asio or standalone Asio
- A service framework such as gRPC if external dependencies are allowed

## Proposed Architecture

```text
Coordinator TCP Server
    |
    | assigns chunk tasks
    v
Worker TCP Clients
    |
    | process chunk files
    v
Metrics Response
    |
    v
Coordinator Aggregator
```

## Coordinator Responsibilities

- Listen on a TCP port
- Accept worker registrations
- Split an input file into chunks
- Assign chunk file paths or byte ranges to workers
- Track task status
- Retry failed tasks
- Receive serialized metrics from workers
- Merge final metrics

## Worker Responsibilities

- Connect to the coordinator
- Request work
- Process assigned log chunks
- Apply the same parser, filters, and metrics aggregation used by the local engine
- Return JSON-like metrics over TCP
- Exit cleanly when the coordinator has no more tasks

## Suggested Protocol

Simple newline-delimited messages are enough for a first implementation:

```text
REGISTER worker_id=worker-1
TASK chunk_id=0 path=chunks/chunk_0.log
RESULT chunk_id=0 bytes=...
NO_WORK
ERROR chunk_id=0 message=...
```

For larger metrics payloads, prefix each message with payload size:

```text
RESULT chunk_id=0 size=18492
{ ... metrics json ... }
```

## Implementation Notes

- Keep the existing `Metrics::toJsonString()` and `Metrics::fromJsonString()` methods.
- Reuse `FileReader::processWorkerFile()` for worker-side parsing.
- Keep coordinator aggregation identical to local coordinator mode.
- Add integration tests using multiple local worker processes before testing across machines.
- Consider a heartbeat message so the coordinator can detect disconnected workers.

This roadmap keeps the current project dependency-free while clearly defining how to evolve it into a real distributed system.
