# Fiesta Retail Observer Design

## Goal

Build a standalone Windows packet observer for Fiesta retail server reconstruction. Its primary job is to capture the exact TCP bytes exchanged between retail server executables, attribute both ends of each connection to PID/executable where Windows can prove that mapping, and preserve enough evidence to reconstruct undocumented server-to-server behavior without modifying the retail binaries.

The observer is a diagnostic tool. It must never require or link against Shine Engine 2 runtime code, packet codecs, databases, configs, or service implementations.

## Evidence and authority order

The observer is intentionally conservative. Use this authority order when classifying traffic:

1. Captured raw TCP bytes from the running retail executables.
2. Exact packet/opcode contracts already recovered from TW2012 retail binaries/PDBs and runtime logs.
3. The supplied FiestaShark source as a reference for passive capture and Fiesta client stream handling.
4. PacketDotNet/SharpPcap behavior only as transport/capture infrastructure.

The supplied old FiestaShark source is useful as capture/reassembly precedent, but its normal parser waits for the Fiesta client encryption setup before it begins interpreting a session. Retail server-to-server links begin with plain S2S traffic such as `0x0801`, so that client-handshake gate must not control whether bytes are recorded.

`GenerateXor` is not an authority for retail cryptography. The supplied utility only emits random bytes; it does not recover or identify a retail XOR table.

## Placement and independence

The source lives in this repository for convenience under:

```text
Shine/tools/FiestaRetailObserver/
```

It is still a standalone project:

- separate .NET solution/project files;
- no CMake integration required to build it;
- no project reference to Shine Engine 2 libraries;
- no inclusion of reconstructed server headers or packet-codec sources;
- can be copied out of this repository and built independently.

Target runtime is Windows x64 with .NET 8. Packet capture uses Npcap through SharpPcap/PacketDotNet. Npcap is an external runtime prerequisite, not a Shine Engine dependency.

## Runtime architecture

```text
Npcap capture device
       |
       v
Packet capture adapter
       |
       +----> raw PCAP writer
       |
       v
TCP segment normalizer
       |
       +----> flow tracker / SYN-FIN-RST lifecycle
       |
       +----> Windows PID/exe resolver
       |
       v
per-direction TCP reassembler
       |
       v
conservative Shine annotator
       |
       v
human-readable evidence log
```

Raw capture and semantic annotation are deliberately separate. A parser bug must never cause evidence loss.

## Checkpoint sequence

### R1 — Exact raw capture with process attribution

Create a console executable named `FiestaRetailObserver.exe` that can:

- list available capture devices;
- select a device explicitly or auto-select the Npcap loopback adapter when available;
- apply a user-supplied BPF filter, with a loopback-oriented default suitable for the local retail server stack;
- record every captured TCP packet to a PCAP file;
- log timestamp, source/destination IP and port, TCP flags, sequence/ack numbers, and exact TCP payload bytes;
- track each connection by the full IPv4 TCP four-tuple;
- resolve active endpoints to owning PID and executable name using Windows TCP owner tables;
- log SYN, FIN, and RST lifecycle events.

PID attribution must be evidence-backed. If Windows cannot resolve an endpoint at that instant, print `PID ? / EXE ?`; do not infer process ownership from port conventions.

Success for R1 is a retail WM/Character run where the observer produces a PCAP plus a text log showing the parallel TCP sessions and, for resolvable rows, the actual process names/PIDs on both ends.

### R2 — TCP stream reconstruction without evidence loss

Add one reassembler per flow direction using TCP sequence numbers. It must handle:

- in-order data;
- out-of-order segments;
- retransmissions;
- overlapping retransmissions;
- duplicate loopback observations;
- capture starting after a TCP handshake.

The raw segment log and PCAP remain authoritative even if reassembly cannot establish a contiguous stream. Reassembly errors are diagnostics, never reasons to discard captured bytes.

Success for R2 is deterministic unit coverage for ordered, out-of-order, duplicate, retransmitted, and overlapping synthetic segment sequences, plus a runtime log that emits contiguous reconstructed byte chunks separately from raw packet payloads.

### R3 — Conservative Shine annotation

Annotate only packet shapes whose wire contract is already established. Initial S2S names include:

- `0x0801` `NC_MISC_S2SCONNECTION_RDY`
- `0x0802` `NC_MISC_S2SCONNECTION_REQ`
- `0x0803` `NC_MISC_S2SCONNECTION_ACK`
- `0x0804` heartbeat request
- `0x0805` heartbeat acknowledgement
- `0x0808` known WM/Login status/population message

The annotator may split fixed-size records only when the exact record size is established by evidence. For any other bytes it prints `UNKNOWN / UNFRAMED` and preserves the entire byte sequence unchanged.

The annotator must never borrow packet definitions from reconstructed Shine Engine code merely because they appear plausible. Recovered retail evidence is the authority.

Success for R3 is tests against exact known byte samples plus a retail capture where initial `01 08` is identified as `0x0801` while unknown traffic remains visibly raw.

### R4 — Optional Fiesta client-session decoding

Client encryption/setup support is a later optional layer. The original FiestaShark behavior can be adapted here if a capture includes actual game-client connections.

R4 is not required for the immediate WM/Character topology investigation and must not block or alter raw S2S capture.

## Component boundaries

### Capture adapter

Owns device enumeration, device selection, BPF setup, capture callbacks, and PCAP persistence. It exposes decoded IPv4/TCP segment records to the rest of the program but contains no Fiesta protocol logic.

### Flow tracker

Owns canonical four-tuples, direction, first/last timestamps, TCP lifecycle flags, and connection identifiers. It does not guess service roles from well-known ports.

### Windows endpoint resolver

Uses `GetExtendedTcpTable` with owner-PID rows to snapshot active IPv4 TCP connections. It matches both directions of a four-tuple so a captured packet can show source and destination ownership where Windows exposes both rows.

Process names are resolved from PID through the Windows process API. Lookup failure is tolerated and logged explicitly.

### TCP reassembler

Pure/testable code. It accepts `(sequence, payload)` for one direction and emits only newly contiguous bytes. Sequence comparisons must account for 32-bit TCP sequence arithmetic. It rejects no raw evidence because the capture layer has already persisted it.

### Shine annotator

Pure/testable code. It accepts contiguous bytes and returns zero or more evidence-backed annotations. Unknown bytes remain unknown. It is not a general Shine Engine codec.

### Evidence logger

Writes a plain-text chronological log. Each raw payload entry includes an exact hex dump. Reassembled chunks and semantic annotations are visually distinct from raw packet entries so later analysis cannot confuse reconstructed stream output with packet boundaries seen on the wire.

## Command-line behavior

Initial CLI surface:

```text
FiestaRetailObserver --list-devices
FiestaRetailObserver [--device <index-or-name>] [--filter <bpf>] [--out <directory>]
```

Defaults:

- output directory: `captures/<timestamp>/`;
- capture filter: TCP traffic on the selected adapter;
- preferred device: Npcap loopback adapter when present, otherwise require an explicit device instead of silently choosing the wrong NIC.

Output files:

```text
capture.pcap
observer.log
```

The log starts with observer version, selected device, applied filter, local time/UTC offset, and whether PID resolution is available.

## Log format

The exact wording may evolve, but entries must retain this information:

```text
13:42:18.133 FLOW OPEN id=7
4WorldManagerServer2.exe [PID 6212] 127.0.0.1:51744
  -> 3CharacterServer2.exe [PID 8940] 127.0.0.1:9030

13:42:18.134 TCP id=7 seq=123456 ack=987654 flags=PSH,ACK payload=2
01 08

13:42:18.134 STREAM id=7 direction=A->B bytes=2
01 08
SHINE 0x0801 NC_MISC_S2SCONNECTION_RDY
```

If ownership or protocol meaning is unknown, the log says so explicitly rather than substituting a likely service name/opcode.

## Error handling

Failure to open Npcap, select a capture device, apply the BPF filter, or create the output files is fatal and produces a direct actionable error.

A malformed/non-TCP packet, PID lookup race, process exit, stream gap, retransmission conflict, or unknown Shine payload is non-fatal. These conditions are logged and capture continues.

Ctrl+C stops capture cleanly, flushes the PCAP/log, prints final packet/flow counts, and exits.

## Testing strategy

Use red-green TDD for all pure logic before wiring capture code.

Portable tests cover:

- four-tuple equality and direction;
- endpoint/PID row matching against synthetic TCP-table snapshots;
- TCP reassembly for ordered, delayed, duplicate, retransmitted, overlapping, and gapped segments;
- known S2S opcode annotation using exact byte samples;
- unknown data preservation.

Windows CI additionally builds the executable and the Windows endpoint resolver. Capture-device integration cannot be reliably exercised in hosted CI, so runtime proof is a controlled retail-server capture on Josh's machine.

No test may assert guessed packet semantics.

## Packaging

Add a Windows CI artifact containing the standalone observer executable and required managed dependencies plus a short README covering Npcap, device listing, loopback capture, output files, and an example command.

Do not bundle any retail Fiesta binaries, reconstructed Shine Engine executables, server data, or user captures into the artifact.

## Non-goals for the first implementation

Do not build a GUI, packet editor/injector, proxy, MITM bridge, native debugger, memory reader, StackObserver replacement, full client decrypter, or comprehensive Shine protocol database.

Do not modify retail process memory or network traffic. The observer is passive.

Do not infer that a process owns a connection because its port number resembles the retail configuration. Only Windows endpoint ownership data is used for PID/executable attribution.