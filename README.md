
# Raspberry Network Guardian

A Linux network monitoring prototype written in modern C++17, featuring raw socket packet capture, Ethernet/IPv4/TCP header parsing, and simplified stateful TCP flow tracking.

The project explores low-level networking, memory management, concurrent execution, and testable systems architecture without relying on a packet capture abstraction library.

**Status:** Engineering prototype under active development. Packet capture is available through the main executable. The complete parsing and connection tracking pipeline is assembled in integration and end-to-end tests.

![C++17](https://img.shields.io/badge/C%2B%2B-17-blue)
![Linux](https://img.shields.io/badge/platform-Linux-green)
![CMake](https://img.shields.io/badge/build-CMake-blue)
![GoogleTest](https://img.shields.io/badge/testing-GoogleTest-blue)

## Table of Contents

- [Overview](#overview)
- [Implementation Status](#implementation-status)
- [System Architecture](#system-architecture)
- [Packet Processing Pipeline](#packet-processing-pipeline)
- [TCP State Machine](#tcp-state-machine)
- [Memory Management](#memory-management)
- [Concurrency Model](#concurrency-model)
- [Architectural Trade-offs](#architectural-trade-offs)
- [Technology Stack](#technology-stack)
- [Project Structure](#project-structure)
- [Quickstart](#quickstart)
- [Docker Development Environment](#docker-development-environment)
- [Testing](#testing)
- [Sanitizers and Coverage](#sanitizers-and-coverage)
- [Deployment](#deployment)
- [Security Considerations](#security-considerations)
- [Performance Evaluation](#performance-evaluation)
- [Known Limitations](#known-limitations)
- [Engineering Roadmap](#engineering-roadmap)

## Overview

Network monitoring systems require efficient packet acquisition, reliable binary parsing, explicit state management, and careful handling of operating system resources.

Raspberry Network Guardian explores these engineering challenges through a modular C++17 implementation targeting the Linux networking stack.

The project focuses on:

- Direct interaction with Linux packet sockets.
- Binary network protocol parsing.
- Separation between transport-level data and domain models.
- Stateful processing of observed TCP traffic.
- Explicit socket and thread lifecycle management.
- Automated testing of individual components and integrated processing flows.
- Reproducible development and build environments.

The project is intended as a systems programming and network infrastructure engineering portfolio project.

It is not currently a production network security appliance, intrusion detection system, or distributed monitoring platform.

## Implementation Status

| Capability | Status |
| --- | --- |
| Linux AF_PACKET socket capture | Implemented |
| Network interface binding | Implemented |
| Dedicated capture thread | Implemented |
| Ethernet frame parsing | Implemented |
| IPv4 header parsing | Implemented |
| TCP header parsing | Implemented |
| Network byte order conversion | Implemented |
| Packet-to-domain mapping | Implemented |
| In-memory connection tracking | Implemented |
| Simplified TCP state machine | Implemented |
| Integrated processing pipeline in tests | Implemented |
| Integrated processing pipeline in main executable | Pending |
| Signal-based shutdown | Implemented with limitations |
| GoogleTest and CTest | Configured |
| Compiler warning configuration | Implemented |
| AddressSanitizer and UndefinedBehaviorSanitizer | Partial build integration |
| Coverage tooling | Configured |
| Docker development environment | Configured |
| Standalone runtime image | Requires improvements |
| Bidirectional TCP flow tracking | Planned |
| Connection expiration | Planned |
| Redis event streaming | Planned |
| SQLite persistence | Planned |
| Operational metrics | Planned |

## System Architecture

The project separates operating system interactions, packet processing, and domain-level state transitions into dedicated components.

```mermaid
flowchart TD
    Kernel["Linux Kernel"]
    Socket["AF_PACKET / SOCK_RAW"]

    subgraph Infrastructure
        Sniffer["RawSocketSniffer"]
    end

    subgraph Application
        Parser["PacketParser"]
        Mapper["PacketMapper"]
        Tracker["ConnectionTracker"]
    end

    subgraph Domain
        Packet["Packet"]
        Connection["Connection"]
        State["StateMachine"]
    end

    Kernel --> Socket
    Socket --> Sniffer

    Sniffer --> Main["Current executable: packet size logging"]

    Sniffer -->|Callback in integration tests| Parser
    Parser --> Mapper
    Mapper --> Packet
    Packet --> Tracker
    Tracker --> Connection
    Tracker --> State
    State -->|Updated state| Tracker
```

### Component Responsibilities

| Component | Responsibility |
| --- | --- |
| RawSocketSniffer | Socket initialization, interface binding, packet reception, capture thread lifecycle |
| PacketParser | Ethernet, IPv4, and TCP header decoding |
| PacketMapper | Conversion from parsed protocol structures to domain packets |
| ConnectionTracker | In-memory connection lookup, creation, updates, and removal |
| StateMachine | Simplified TCP state transition rules |
| ConnectionKey | Directional identification of observed TCP flows |
| Packet | Domain representation of relevant packet metadata |
| main.cpp | Application initialization, packet size logging, and shutdown coordination |

The architecture follows a layered organization with explicit component responsibilities.

It does not yet implement a complete ports-and-adapters architecture or a fully integrated production application.

### Runtime Composition

The current executable initializes RawSocketSniffer and registers a callback that logs the size of captured packets.

The complete processing pipeline is composed separately in integration and end-to-end tests.

Connecting the existing application and domain components to the main executable is a primary development objective.

## Packet Processing Pipeline

The processing pipeline transforms raw network frames into domain-level connection state.

```mermaid
flowchart TD
    Frame["Captured frame"]
    Ethernet["Parse Ethernet header"]
    IPv4["Parse IPv4 header"]
    TCP["Parse TCP header"]
    Parsed["ParsedPacket"]
    Domain["Domain Packet"]
    Lookup["Connection lookup"]
    Transition["State transition"]
    Update["Update or remove connection"]
    Reject["Reject unsupported or invalid frame"]

    Frame --> Ethernet
    Ethernet -->|IPv4 EtherType| IPv4
    Ethernet -->|Unsupported or too short| Reject

    IPv4 -->|Supported TCP packet| TCP
    IPv4 -->|Invalid or unsupported| Reject

    TCP -->|Minimum header available| Parsed
    TCP -->|Insufficient data| Reject

    Parsed --> Domain
    Domain --> Lookup
    Lookup --> Transition
    Transition --> Update
```

### 1. Raw Socket Capture

The capture component opens a Linux packet socket using:

- Address family: AF_PACKET.
- Socket type: SOCK_RAW.
- Protocol selection: ETH_P_ALL.

The socket is bound to a selected network interface using its interface index.

A dedicated worker thread receives frames through recvfrom().

The current implementation uses a reusable 65,536-byte stack buffer and a requested one-second socket receive timeout.

Packet data is passed to a registered callback.

The implementation does not currently configure promiscuous mode, kernel-level packet filtering, or memory-mapped packet rings.

### 2. Ethernet Parsing

The parser validates the minimum Ethernet header length and extracts:

- Source MAC address.
- Destination MAC address.
- EtherType.

Only IPv4 Ethernet frames are accepted by the current parser.

VLAN-tagged frames and other link-layer formats are not fully supported.

### 3. IPv4 Parsing

The IPv4 parser extracts:

- IP version.
- Internet Header Length (IHL).
- Total length.
- Protocol identifier.
- Source address.
- Destination address.

The parser checks the IP version, minimum header length, and availability of the indicated IPv4 header.

The TCP header offset is calculated using the IPv4 IHL field.

Only TCP traffic is accepted.

IPv4 fragmentation, checksum verification, and complete total-length validation are not yet implemented.

### 4. TCP Parsing

The TCP parser extracts:

- Source port.
- Destination port.
- Sequence number.
- Acknowledgement number.
- SYN flag.
- ACK flag.
- FIN flag.
- RST flag.

Network byte order values are converted to host byte order.

The current implementation validates the availability of the minimum TCP header but does not fully validate the TCP data offset or TCP options.

Application payloads are not interpreted.

### 5. Domain Mapping

PacketMapper converts ParsedPacket into a Packet domain object.

The domain model contains the metadata required by the connection tracker without retaining pointers into the original capture buffer.

This separation allows domain logic to operate independently of raw socket and protocol parsing details.

### 6. Connection Tracking

ConnectionTracker maintains connection records in an std::unordered_map.

The current connection key contains:

```text
source_ip
destination_ip
source_port
destination_port
```

New entries are created when a previously unknown flow contains a SYN packet without the ACK flag.

Packets belonging to an existing directional key update the stored state, sequence number, and acknowledgement number.

Entries are removed when the state machine returns CLOSED.

The current key is directional. Reverse-direction packets do not automatically resolve to the same connection record.

## TCP State Machine

The project implements a simplified, flag-driven TCP state model.

```mermaid
stateDiagram-v2
    [*] --> CLOSED

    CLOSED --> SYN_RECEIVED: SYN without ACK
    SYN_RECEIVED --> ESTABLISHED: ACK
    ESTABLISHED --> FIN_WAIT: FIN
    FIN_WAIT --> CLOSED: ACK

    SYN_RECEIVED --> CLOSED: RST
    ESTABLISHED --> CLOSED: RST
    FIN_WAIT --> CLOSED: RST

    TIME_WAIT --> CLOSED: Any packet

    note right of TIME_WAIT
        Defined in the state model
        but not reached through the
        normal transition path.
    end note
```

### Transition Rules

| Current State | Observed Condition | Next State |
| --- | --- | --- |
| CLOSED | SYN without ACK | SYN_RECEIVED |
| SYN_RECEIVED | ACK | ESTABLISHED |
| ESTABLISHED | FIN | FIN_WAIT |
| FIN_WAIT | ACK | CLOSED |
| TIME_WAIT | Any packet | CLOSED |
| Any state | RST | CLOSED |
| Any state | No matching transition | Unchanged |

RST handling takes precedence over other transition rules.

### Connection Tracking Semantics

The state machine represents an educational approximation of observed TCP flow state.

It does not implement a complete TCP endpoint state machine.

Current limitations include:

- Directional rather than bidirectional connection identity.
- No complete three-way handshake validation.
- No sequence or acknowledgement window validation.
- No explicit retransmission handling.
- No comprehensive half-close semantics.
- No connection expiration policy.
- No functional TIME_WAIT timer.

The sequence and acknowledgement numbers are stored as metadata rather than used to validate TCP protocol correctness.

The state machine should therefore not be considered RFC-compliant TCP connection tracking.

## Memory Management

The implementation uses C++ value types, explicit resource ownership, and reusable capture storage.

### Capture Buffer

RawSocketSniffer allocates a fixed-size buffer on the capture thread stack.

```text
Capture buffer capacity: 65,536 bytes
```

The buffer is reused across receive operations.

This avoids allocating a new capture buffer for every packet.

However, recvfrom() still transfers packet data from kernel space into user space. The current implementation is not a zero-copy capture engine.

### Buffer Ownership and Lifetime

The capture callback receives a borrowed pointer and a length.

The callback does not own the underlying buffer.

```mermaid
flowchart TD
    Buffer["Reusable capture buffer"]
    Callback["Borrowed pointer and length"]
    Parser["PacketParser"]
    Parsed["ParsedPacket value"]
    Domain["Packet value"]
    Storage["Connection record"]

    Buffer --> Callback
    Callback --> Parser
    Parser --> Parsed
    Parsed --> Domain
    Domain --> Storage
```

Consumers must process or copy the received data before the buffer is reused.

The callback must not retain the pointer for asynchronous processing without establishing independent storage ownership.

ParsedPacket and Packet are returned as values, allowing the processing pipeline to avoid retaining references to the original capture buffer.

### Resource Ownership

RawSocketSniffer owns:

- A Linux socket file descriptor.
- A worker thread.
- An atomic running flag.
- A registered callback.

Its destructor invokes stop(), which joins the worker and closes the socket.

This provides a basic RAII-style lifecycle, although the socket is still managed through an integer descriptor rather than a dedicated resource wrapper.

Additional exception safety and lifecycle synchronization are required.

### Binary Parsing Safety

The parser currently uses reinterpret_cast-based reads for several multi-byte protocol fields.

These reads may violate alignment requirements and C++ object-access rules.

A future revision should replace them with alignment-safe byte decoding or memcpy-based reads into appropriately typed local variables.

This is particularly relevant when targeting ARM-based Linux systems.

### Connection Storage

Connection records are stored in an unordered hash map.

For N tracked connections:

| Operation | Expected Complexity | Worst Case |
| --- | --- | --- |
| Connection lookup | O(1) | O(N) |
| Connection insertion | Amortized O(1) | O(N) |
| Connection removal | O(1) | O(N) |
| State transition | O(1) | O(1) |
| Active connection count | O(1) | O(1) |
| Connection storage | O(N) | O(N) |

These are theoretical complexity characteristics, not measured performance results.

The current implementation does not bound the number of stored connections or expire inactive entries.

## Concurrency Model

The application uses a dedicated capture worker and a coordinating main thread.

```mermaid
sequenceDiagram
    participant M as Main Thread
    participant S as RawSocketSniffer
    participant W as Capture Worker
    participant K as Linux Kernel
    participant C as Packet Callback

    M->>S: Configure callback
    M->>S: start()
    S->>K: Create and bind socket
    S->>W: Start worker thread

    loop While running
        W->>K: recvfrom()
        K-->>W: Frame or receive error
        W->>C: Invoke callback
        C-->>W: Processing completed
    end

    M->>S: stop()
    S->>W: Set running flag to false
    W-->>S: Worker exits
    S->>S: Join worker
    S->>K: Close socket
```

### Capture Execution

The callback is invoked synchronously on the capture worker thread.

This design avoids an additional queue and simplifies buffer lifetime management.

However, expensive callback operations delay subsequent packet reception.

There is currently no bounded processing queue, worker pool, or explicit backpressure mechanism.

### Synchronization

The running flag is implemented using std::atomic<bool>.

This protects access to the flag itself but does not establish thread safety for all operations on the sniffer.

The current implementation assumes that callback configuration and lifecycle operations are externally coordinated.

ConnectionTracker does not provide internal synchronization for concurrent access.

### Shutdown Behavior

The application registers handlers for SIGINT and SIGTERM.

The main loop observes a shutdown flag and invokes the sniffer stop operation.

The requested receive timeout is intended to allow the capture worker to periodically observe the running flag.

The current shutdown implementation has several limitations:

- Signal handlers perform stream output, which is not async-signal-safe.
- Socket timeout configuration errors are not checked.
- The worker is joined before the socket is closed.
- Fatal receive errors are not fully propagated to the main application.

A deterministic shutdown mechanism and explicit lifecycle state management are planned improvements.

## Architectural Trade-offs

| Decision | Benefit | Limitation |
| --- | --- | --- |
| AF_PACKET raw sockets | Direct Linux networking access | Linux-specific and requires privileges |
| Custom packet parser | Explicit control over protocol decoding | Increased correctness and maintenance burden |
| Fixed capture buffer | Predictable capture storage | Fixed capacity and truncation concerns |
| Blocking receive thread | Simple execution model | Limited scaling and shutdown flexibility |
| Synchronous callback | Straightforward ownership model | Processing delays affect capture throughput |
| Value-based domain objects | Clear ownership and testability | Metadata copying |
| Hash-based connection storage | Efficient average lookup | Memory growth and collision sensitivity |
| Simplified state machine | Small, independently testable transition model | Incomplete TCP protocol semantics |
| In-memory connection state | Low infrastructure complexity | State is lost on restart |
| Layered architecture | Separation of infrastructure and domain logic | Application composition remains incomplete |
| Docker development environment | Consistent toolchain setup | Linux networking behavior depends on host configuration |

### Raw Sockets vs Packet Capture Libraries

Direct AF_PACKET access provides an opportunity to study Linux socket behavior, protocol layouts, resource management, and packet processing.

A library such as libpcap would reduce platform-specific implementation work and provide mature packet capture abstractions.

The current approach prioritizes systems programming experience and explicit implementation control.

### Synchronous Processing vs Queued Processing

Synchronous callbacks reduce architectural complexity and avoid queue-related ownership and synchronization problems.

A bounded queue could separate capture from processing, but it would introduce additional copying or buffer ownership requirements, scheduling overhead, and backpressure decisions.

Such changes should be driven by measured packet loss and processing bottlenecks.

### In-Memory State vs External Persistence

In-memory tracking avoids introducing external storage dependencies into the packet processing path.

Redis and SQLite are planned extensions for event distribution and persistence, respectively.

Neither integration is currently implemented.

External storage should not be introduced into the capture hot path without evaluating its latency and failure characteristics.

## Technology Stack

| Domain | Technology |
| --- | --- |
| Language | C++17 |
| Platform | Linux |
| Networking | AF_PACKET, POSIX sockets, Ethernet, IPv4, TCP |
| Concurrency | std::thread, std::atomic |
| Data Structures | std::unordered_map, std::optional |
| Build System | CMake, Ninja |
| Testing | GoogleTest, CTest |
| Memory Diagnostics | AddressSanitizer, UndefinedBehaviorSanitizer |
| Coverage | gcovr |
| Development Automation | Just |
| Containerization | Docker, Docker Compose |
| Deployment Target | Linux service management |

## Project Structure

```text
raspberry-network-guardian/
├── include/network_guardian/
│   ├── application/
│   ├── domain/
│   ├── infrastructure/
│   └── interfaces/
├── src/
│   ├── application/
│   │   ├── ConnectionTracker.cpp
│   │   ├── PacketMapper.cpp
│   │   └── PacketParser.cpp
│   ├── domain/
│   │   └── StateMachine.cpp
│   ├── infrastructure/
│   │   ├── RawSocketSniffer.cpp
│   │   ├── PacketInjector.cpp
│   │   ├── RedisClient.cpp
│   │   └── SQLiteRepository.cpp
│   ├── interfaces/
│   └── main.cpp
├── tests/
│   ├── unit/
│   ├── integration/
│   └── e2e/
├── cmake/
│   ├── CompilerWarnings.cmake
│   ├── Coverage.cmake
│   ├── Dependencies.cmake
│   └── Sanitizers.cmake
├── docker/
│   ├── Dockerfile.dev
│   ├── Dockerfile.runtime
│   └── docker-compose.yml
├── scripts/
├── CMakeLists.txt
├── justfile
├── LICENSE
└── README.md
```

PacketInjector, RedisClient, and SQLiteRepository are currently placeholders for future infrastructure capabilities.

## Quickstart

### Requirements

- Linux environment.
- C++17-compatible GCC or Clang compiler.
- CMake 3.20 or newer.
- Ninja.
- Git.
- Network access for downloading GoogleTest when tests are enabled.

Optional development tools:

- Docker Engine and Docker Compose v2.
- Just.
- gcovr.
- clang-format.
- GDB.

Native Linux is recommended for packet capture testing.

Containerized or virtualized environments may expose different network interfaces and capture behavior.

### 1. Install Build Dependencies

On Ubuntu or Debian-based distributions:

```bash
sudo apt update

sudo apt install -y \
    build-essential \
    cmake \
    ninja-build \
    git \
    iproute2 \
    iputils-ping
```

### 2. Clone the Repository

```bash
git clone https://github.com/Endershade98/raspberry-network-guardian.git

cd raspberry-network-guardian
```

### 3. Configure and Build

```bash
cmake -S . -B build -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DENABLE_TESTS=ON

cmake --build build
```

The main executable is generated at:

```text
build/network_guardian
```

The test executable is generated at:

```text
build/all_tests
```

GoogleTest 1.14.0 is downloaded through CMake FetchContent when tests are enabled.

### 4. Select a Network Interface

List available interfaces:

```bash
ip -brief link
```

The executable accepts the interface name as its first command-line argument.

The default interface is eth0.

Actual interface names depend on the Linux environment.

### 5. Run the Capture Prototype

Use an isolated, authorized development environment.

For local loopback testing:

```bash
sudo ./build/network_guardian lo
```

Generate local test traffic from another terminal:

```bash
ping -c 3 127.0.0.1
```

Illustrative output:

```text
[INFO] Raspberry Network Guardian starting
[INFO] Interface: lo
[INFO] Capture started
[PACKET] captured ... bytes
```

The current executable reports captured packet sizes.

It does not yet display parsed protocol metadata or tracked connection state.

Press Ctrl+C to request shutdown.

### 6. Release Build

```bash
cmake -S . -B build-release -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DENABLE_TESTS=OFF

cmake --build build-release
```

Release builds are intended for future performance evaluation.

No verified throughput or latency guarantees are currently provided.

### Just-Based Workflow

The repository includes a justfile for common development operations.

```bash
just configure
just build
just test
```

Run the capture executable on loopback:

```bash
just run-root
```

The run-root recipe already invokes sudo.

## Docker Development Environment

The development image uses Ubuntu 24.04 and includes a C++ toolchain, CMake, Ninja, debugging tools, and coverage utilities.

### Build the Development Image

```bash
docker compose \
    -f docker/docker-compose.yml \
    build build
```

### Compile the Project

```bash
docker compose \
    -f docker/docker-compose.yml \
    run --rm build
```

The Compose configuration mounts the repository and uses a named volume for build artifacts.

### Run Tests

The repository defines a dedicated tests service.

```bash
docker compose \
    -f docker/docker-compose.yml \
    run --rm tests
```

This service configures the project, compiles it, and executes CTest.

The current service uses privileged mode and host networking.

Run it only on a trusted development machine or isolated Linux environment.

The existing just docker-test recipe invokes the build service rather than the tests service. Use the explicit Compose command until that recipe is corrected.

### Runtime Image Status

A separate runtime Dockerfile is present.

The current runtime image expects a previously compiled binary at build/network_guardian in the Docker build context.

It is not yet a self-contained multi-stage build.

The runtime Compose command also requires alignment with the Dockerfile ENTRYPOINT.

For these reasons, the standalone runtime container is not presented as a verified deployment quickstart.

## Testing

The repository uses GoogleTest and CTest.

Tests are organized into unit, integration, and end-to-end categories.

### Unit Tests

Unit tests cover selected behavior involving:

- Packet and connection domain models.
- Packet parser input validation.
- TCP flag extraction.
- Connection creation.
- Simplified connection state transitions.
- Connection removal following RST.
- Raw socket component behavior.

### Integration Tests

Integration tests exercise interactions between components, including:

- Parser-to-mapper-to-tracker processing.
- Raw socket capture and parser integration.
- Loopback traffic capture.
- Sniffer start and stop behavior.

### End-to-End Tests

The end-to-end pipeline test assembles:

```mermaid
flowchart LR
    Traffic["Local TCP traffic"]
    Sniffer["RawSocketSniffer"]
    Parser["PacketParser"]
    Mapper["PacketMapper"]
    Tracker["ConnectionTracker"]

    Traffic --> Sniffer
    Sniffer --> Parser
    Parser --> Mapper
    Mapper --> Tracker
```

The test creates local TCP traffic and checks whether the integrated processing callback receives a parsable packet.

It does not verify every stage of a complete bidirectional TCP connection lifecycle.

### Run All Tests

```bash
ctest --test-dir build --output-on-failure
```

List discovered tests:

```bash
ctest --test-dir build -N
```

Run the GoogleTest executable directly:

```bash
./build/all_tests
```

Run selected test suites:

```bash
./build/all_tests \
    --gtest_filter='ParserTest.*:ConnectionTrackerTest.*'
```

### Privileged Network Tests

Some tests require access to Linux raw sockets.

Tests may report skipped results when raw socket initialization fails.

On an isolated and authorized Linux development environment, the complete test executable can be run with the required privileges:

```bash
sudo ./build/all_tests
```

A successful unprivileged test run does not necessarily mean that all network capture tests were executed.

### Testing Limitations

Current limitations include:

- Synthetic packet fixtures do not always represent fully valid protocol frames.
- Some tests depend on local network activity and timing.
- The end-to-end test uses a fixed local TCP port.
- Privilege-dependent tests may be skipped.
- Bidirectional flow tracking is not validated.
- Malformed packet coverage remains incomplete.
- The main executable does not yet assemble the full tested pipeline.

Future improvements should include deterministic packet fixtures, malformed-input tests, protocol edge cases, and explicit verification of complete flow-state transitions.

## Sanitizers and Coverage

### Compiler Warnings

The CMake build includes a dedicated warning configuration.

Enabled warnings include:

```text
-Wall
-Wextra
-Wpedantic
-Wconversion
-Wsign-conversion
-Wshadow
-Wnon-virtual-dtor
-Wold-style-cast
```

The warning configuration is applied to the core library and main executable.

### AddressSanitizer and UndefinedBehaviorSanitizer

The project includes CMake support for:

- AddressSanitizer (ASan).
- UndefinedBehaviorSanitizer (UBSan).

These tools help identify memory errors and selected forms of undefined behavior.

The sanitizer configuration can be requested with:

```bash
cmake -S . -B build-sanitize -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DENABLE_SANITIZERS=ON \
    -DENABLE_TESTS=ON
```

The current CMake integration applies sanitizer instrumentation to the static core library but does not consistently propagate the required compiler and linker flags to all final executables.

This may cause linker failures or incomplete instrumentation.

The intended validation workflow, once target configuration is corrected, is:

```bash
cmake --build build-sanitize

ctest --test-dir build-sanitize \
    --output-on-failure
```

No sanitizer-clean execution claim is currently made.

### Code Coverage

Install gcovr if it is not already available.

The repository provides a coverage workflow through Just:

```bash
just coverage
```

The coverage script runs CTest and generates a textual coverage summary for selected source directories.

The script configures a minimum line coverage threshold of 65%.

This threshold is a quality gate, not a measured coverage result.

No verified coverage percentage is currently published.

A future revision should generate machine-readable and HTML reports for automated CI execution.

## Deployment

The CMake configuration provides install targets for the executable and a systemd service directory.

The justfile also includes service management recipes.

The intended deployment model is a Linux background service.

Before enabling a system service, the following must be verified:

- Availability of the systemd unit file.
- Alignment between the installed binary path and ExecStart.
- Network interface configuration.
- Required Linux capabilities.
- Shutdown behavior.
- Service restart policy.
- Logging configuration.
- Runtime resource limits.

The current deployment artifacts are not presented as a verified production installation.

A hardened service configuration remains part of the engineering roadmap.

## Security Considerations

The application processes network data at a low level and therefore requires careful validation and resource management.

### Capture Authorization

Packet capture must only be performed on systems and networks where the operator has explicit authorization.

Captured traffic may contain confidential information.

The current project focuses on protocol metadata and does not provide application payload analysis.

### Linux Capabilities

AF_PACKET socket creation requires the appropriate Linux privileges, typically CAP_NET_RAW.

Running the complete process with root privileges increases the impact of implementation defects.

Future deployment configurations should use the minimum necessary capabilities and appropriate process isolation.

### Input Validation

Network frames must be treated as untrusted input.

Current validation covers selected minimum lengths and supported protocol identifiers.

Additional validation is required for:

- IPv4 total length.
- IPv4 fragmentation.
- TCP data offset.
- Link-layer framing.
- Truncated packet handling.
- Malformed header combinations.
- Alignment-safe field decoding.

The current loopback-specific frame handling also requires stricter bounds checks and a consistent link-layer contract.

### Resource Exhaustion

The current connection table has no maximum size or expiration policy.

Sustained creation of incomplete connections may increase memory consumption.

Future improvements should introduce:

- Bounded connection storage.
- Idle connection expiration.
- Explicit eviction policies.
- Operational resource metrics.

### Container Security

The current Compose network testing and runtime services use privileged mode and host networking.

These settings are development-oriented and grant broader access than the intended capture capability requires.

They should be replaced with a least-privilege configuration before deployment.

## Performance Evaluation

The project uses a reusable capture buffer, asynchronous thread coordination, and hash-based connection lookup.

These design choices provide a foundation for performance experimentation.

They do not establish measured high-throughput or low-latency behavior.

### Theoretical Processing Cost

The current parser reads a bounded set of protocol header fields.

For the supported protocol layout, header parsing and domain mapping perform a bounded amount of work per packet.

Connection lookup has expected constant-time complexity under normal hash distribution.

Actual processing cost depends on:

- Kernel-to-user packet transfer.
- System call overhead.
- Cache locality.
- Hash table allocation and rehashing.
- Callback execution time.
- Logging overhead.
- CPU architecture.
- Network interface behavior.

### Potential Bottlenecks

| Area | Potential Cost |
| --- | --- |
| recvfrom() | System call overhead per received frame |
| Kernel-to-user copying | Memory bandwidth and data transfer |
| Per-packet console logging | I/O latency and synchronization overhead |
| Connection insertion | Dynamic allocation and hash table growth |
| Synchronous callbacks | Capture thread processing delays |
| Unbounded connection storage | Increasing memory usage |
| Lack of kernel filtering | Processing traffic outside the supported protocol scope |

### Proposed Benchmark Scenarios

| Scenario | Objective |
| --- | --- |
| Parser-only synthetic frames | Measure header decoding cost |
| Parser and mapper pipeline | Measure metadata transformation overhead |
| Existing connection updates | Evaluate steady-state tracking cost |
| New connection insertion | Evaluate allocation and hash table behavior |
| Local capture workload | Measure end-to-end processing rate |
| Logging enabled vs disabled | Quantify console output overhead |
| Increasing connection cardinality | Evaluate memory scaling |
| Malformed packet workload | Evaluate rejection behavior |
| Raspberry Pi vs x86-64 Linux | Compare architecture-dependent behavior |

### Metrics to Collect

- Captured packets per second.
- Successfully parsed packets per second.
- Packet rejection rate.
- Kernel packet drop statistics.
- Median and tail processing latency.
- CPU utilization.
- Resident memory usage.
- Memory usage per tracked connection.
- Connection insertion and lookup latency.
- Shutdown completion time.

### Benchmark Methodology

Performance experiments should document:

- Hardware and CPU architecture.
- Linux kernel version.
- Compiler version and optimization flags.
- Build configuration.
- Packet sizes and traffic distribution.
- Connection cardinality.
- Logging configuration.
- Test duration and number of repetitions.

Parser microbenchmarks should be separated from end-to-end packet capture benchmarks.

Potential optimizations should be evaluated only after a reproducible baseline has been established.

### Future Optimization Candidates

- Kernel-level packet filtering.
- Reduced hot-path logging.
- Connection table capacity management.
- Bounded packet processing queues.
- Batched packet reception.
- Memory-mapped AF_PACKET capture.
- Improved data locality.

These are future evaluation candidates rather than currently implemented optimizations.

### Benchmark Status

No reproducible throughput, latency, or packet loss benchmark results are currently published.

## Known Limitations

| Area | Current Limitation |
| --- | --- |
| Runtime Composition | Main executable logs packet sizes without running the full processing pipeline |
| Protocol Support | Limited to selected Ethernet/IPv4/TCP layouts |
| Link-Layer Handling | Loopback framing logic requires correction and bounds validation |
| Binary Parsing | Multi-byte pointer casts may violate alignment and object-access requirements |
| IPv4 Validation | Incomplete total-length and fragmentation handling |
| TCP Validation | TCP data offset and options are not fully validated |
| Flow Identity | Directional connection keys |
| TCP Semantics | Simplified flag-based state machine |
| Connection Lifetime | No idle timeout or eviction policy |
| Memory Growth | Connection table is unbounded |
| Concurrency | No complete lifecycle or tracker synchronization policy |
| Shutdown | Receive timeout and signal handling require hardening |
| Error Propagation | Fatal capture errors are not fully reported |
| Performance | No measured throughput or latency baseline |
| Observability | No structured operational metrics |
| Sanitizers | Incomplete target-level build integration |
| Testing | Privilege-dependent and timing-sensitive tests |
| Docker | Runtime image is not independently reproducible |
| Deployment | Service installation requires validation |
| Persistence | Redis and SQLite integrations are not implemented |

These limitations prevent the current project from being classified as a production-ready monitoring daemon.

## Engineering Roadmap

### Priority 0 — Correctness and Memory Safety

- [ ] Integrate PacketParser, PacketMapper, and ConnectionTracker into the main executable.
- [ ] Replace unsafe binary pointer casts with alignment-safe decoding.
- [ ] Validate IPv4 total length and fragmentation.
- [ ] Validate TCP data offset and header boundaries.
- [ ] Correct loopback frame handling.
- [ ] Detect and handle truncated packet data.
- [ ] Remove unsafe operations from signal handlers.
- [ ] Implement deterministic socket and thread shutdown.
- [ ] Correct sanitizer instrumentation and linking.

### Priority 1 — Connection Tracking Reliability

- [ ] Introduce canonical bidirectional flow keys.
- [ ] Preserve packet direction within connection records.
- [ ] Improve TCP handshake and teardown semantics.
- [ ] Introduce idle connection expiration.
- [ ] Bound connection table memory usage.
- [ ] Define connection eviction policies.
- [ ] Establish an explicit concurrency ownership model.
- [ ] Propagate capture worker failures to the application.

### Priority 2 — Testing and Operational Quality

- [ ] Improve deterministic packet fixtures.
- [ ] Add malformed packet regression tests.
- [ ] Add bidirectional connection lifecycle tests.
- [ ] Evaluate parser fuzz testing.
- [ ] Validate sanitizer-enabled builds.
- [ ] Separate privileged network tests from pure unit tests.
- [ ] Correct Docker and Just development workflows.
- [ ] Configure automated CI validation.
- [ ] Introduce structured logging and operational metrics.
- [ ] Publish reproducible performance benchmarks.

### Priority 3 — Deployment and Performance

- [ ] Introduce a self-contained multi-stage runtime image.
- [ ] Replace privileged containers with least-privilege execution.
- [ ] Validate systemd service installation.
- [ ] Evaluate kernel-level packet filtering.
- [ ] Evaluate batched and memory-mapped packet capture.
- [ ] Establish Raspberry Pi performance baselines.

### Priority 4 — Infrastructure Extensions

- [ ] Introduce Redis-based event distribution.
- [ ] Introduce SQLite persistence.
- [ ] Expose operational metrics.
- [ ] Evaluate a monitoring API.
- [ ] Evaluate distributed monitoring architecture.

Infrastructure extensions should follow demonstrated requirements and measured bottlenecks rather than precede correctness and reliability improvements.

## Engineering Goals

This project is developed to strengthen practical expertise in:

- Modern C++ systems programming.
- Linux networking.
- Binary protocol parsing.
- Resource ownership and memory safety.
- Concurrent execution.
- Stateful event processing.
- Testable software architecture.
- Performance measurement.
- Reliable infrastructure development.

## License

See the [LICENSE](LICENSE) file for licensing information.
