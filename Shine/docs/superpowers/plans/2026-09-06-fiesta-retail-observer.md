# Fiesta Retail Observer Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a standalone Windows x64 `.NET 8` passive packet observer that records exact Fiesta retail TCP evidence, attributes endpoints to PID/process when Windows can prove ownership, reconstructs TCP streams without discarding raw evidence, and conservatively annotates known Shine S2S opcodes.

**Architecture:** Keep transport capture, raw PCAP persistence, flow tracking, endpoint ownership, TCP reassembly, and Shine annotation in separate units. `FiestaRetailObserver.Core` is portable and testable without Npcap; `FiestaRetailObserver` is the Windows host that owns Npcap/SharpPcap, `GetExtendedTcpTable`, file I/O, Ctrl+C shutdown, and runtime integration. Raw packet bytes are persisted before any reassembly or protocol interpretation.

**Tech Stack:** C# 12, .NET 8, Windows x64, SharpPcap 6.3.1, PacketDotNet 1.4.8, Npcap runtime, MSTest.TestFramework 4.4.0, MSTest.TestAdapter 4.4.0, Microsoft.NET.Test.Sdk 18.9.0, GitHub Actions Windows 2022 + Ubuntu 24.04.

**Spec:** `Shine/docs/superpowers/specs/2026-09-06-fiesta-retail-observer-design.md`

## Global Constraints

- Work directly on `main`; do not create another branch unless explicitly requested.
- Source lives under `Shine/tools/FiestaRetailObserver/` but must not reference or link any Shine Engine 2 runtime project/library.
- Target host runtime is Windows x64 with .NET 8.
- Npcap is an external runtime prerequisite; do not bundle retail executables or captures.
- Raw PCAP and raw TCP payload logs are authoritative and must be written independently of stream/protocol parsing success.
- PID/process attribution comes only from Windows endpoint ownership data; unknown ownership is printed as unknown.
- Do not hard-code the old Fiesta service port list. Default capture filter is `tcp`; user may supply a BPF expression.
- Do not guess protocol meanings. Unknown data stays `UNKNOWN / UNFRAMED`.
- R4 client encryption/decryption is outside this implementation.

## File Structure

```text
Shine/tools/FiestaRetailObserver/
  FiestaRetailObserver.sln
  README.md
  src/
    FiestaRetailObserver.Core/
      FiestaRetailObserver.Core.csproj
      Network/TcpEndpoint.cs
      Network/TcpFlowKey.cs
      Network/TcpFlags.cs
      Network/CapturedTcpSegment.cs
      Network/FlowTracker.cs
      Ownership/OwnedTcpRow.cs
      Ownership/EndpointOwnershipMatcher.cs
      Reassembly/TcpSequence.cs
      Reassembly/TcpStreamReassembler.cs
      Protocol/ShineAnnotation.cs
      Protocol/ShineAnnotator.cs
      Text/HexFormatter.cs
    FiestaRetailObserver/
      FiestaRetailObserver.csproj
      Program.cs
      Cli/CliOptions.cs
      Capture/CaptureDeviceSelector.cs
      Capture/NpcapCaptureSession.cs
      Capture/PcapCaptureWriter.cs
      Ownership/WindowsTcpOwnerResolver.cs
      Ownership/ProcessNameResolver.cs
      Logging/EvidenceLogWriter.cs
      Runtime/ObserverRuntime.cs
  tests/
    FiestaRetailObserver.Core.Tests/
      FiestaRetailObserver.Core.Tests.csproj
      TcpFlowKeyTests.cs
      EndpointOwnershipMatcherTests.cs
      TcpStreamReassemblerTests.cs
      ShineAnnotatorTests.cs
      HexFormatterTests.cs
.github/workflows/fiesta-retail-observer.yml
```

The root `.gitignore` currently ignores `*.sln`; add a narrow exception for this one tracked standalone solution.

---

### Task 1: Scaffold the standalone solution and lock flow identity in red tests

**Files:**
- Modify: `.gitignore`
- Create: `Shine/tools/FiestaRetailObserver/FiestaRetailObserver.sln`
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver.Core/FiestaRetailObserver.Core.csproj`
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver.Core/Network/TcpEndpoint.cs`
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver.Core/Network/TcpFlowKey.cs`
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver.Core/Network/TcpFlags.cs`
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver.Core/Network/CapturedTcpSegment.cs`
- Create: `Shine/tools/FiestaRetailObserver/tests/FiestaRetailObserver.Core.Tests/FiestaRetailObserver.Core.Tests.csproj`
- Create: `Shine/tools/FiestaRetailObserver/tests/FiestaRetailObserver.Core.Tests/TcpFlowKeyTests.cs`

**Interfaces:**
- `readonly record struct TcpEndpoint(IPAddress Address, ushort Port)`
- `readonly record struct TcpFlowKey(TcpEndpoint A, TcpEndpoint B)` with `Create(TcpEndpoint source, TcpEndpoint destination)` and `DirectionOf(...)`.
- `enum FlowDirection { AToB, BToA }`
- `[Flags] enum TcpFlags { None, Fin, Syn, Rst, Psh, Ack, Urg, Ece, Cwr }`
- `sealed record CapturedTcpSegment(DateTimeOffset Timestamp, TcpEndpoint Source, TcpEndpoint Destination, uint Sequence, uint Acknowledgment, TcpFlags Flags, byte[] Payload)`

- [ ] **Step 1: Add the narrow `.sln` ignore exception**

Append:

```gitignore
!Shine/tools/FiestaRetailObserver/FiestaRetailObserver.sln
```

- [ ] **Step 2: Create the projects and solution**

Core project:

```xml
<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <TargetFramework>net8.0</TargetFramework>
    <ImplicitUsings>enable</ImplicitUsings>
    <Nullable>enable</Nullable>
    <LangVersion>12.0</LangVersion>
  </PropertyGroup>
</Project>
```

Test project references Core and these exact packages:

```xml
<PackageReference Include="Microsoft.NET.Test.Sdk" Version="18.9.0" />
<PackageReference Include="MSTest.TestAdapter" Version="4.4.0" />
<PackageReference Include="MSTest.TestFramework" Version="4.4.0" />
```

- [ ] **Step 3: Write the failing canonical-flow tests**

```csharp
[TestMethod]
public void ReversedEndpointsProduceSameFlowKey()
{
    var a = new TcpEndpoint(IPAddress.Loopback, 51000);
    var b = new TcpEndpoint(IPAddress.Loopback, 9030);
    Assert.AreEqual(TcpFlowKey.Create(a, b), TcpFlowKey.Create(b, a));
}

[TestMethod]
public void DirectionIsStableForBothPacketDirections()
{
    var a = new TcpEndpoint(IPAddress.Parse("127.0.0.1"), 51000);
    var b = new TcpEndpoint(IPAddress.Parse("127.0.0.1"), 9030);
    var key = TcpFlowKey.Create(a, b);
    Assert.AreNotEqual(key.DirectionOf(a, b), key.DirectionOf(b, a));
}
```

Canonical endpoint ordering compares address bytes lexicographically, then port numerically. Do not classify client/server by port magnitude.

- [ ] **Step 4: Run the focused tests and verify RED**

```bash
dotnet test Shine/tools/FiestaRetailObserver/tests/FiestaRetailObserver.Core.Tests/FiestaRetailObserver.Core.Tests.csproj --filter TcpFlowKeyTests
```

Expected: compile failure because the model types are not implemented yet.

- [ ] **Step 5: Implement the minimal flow types and verify GREEN**

Run the same command; expected PASS.

- [ ] **Step 6: Commit**

```bash
git add .gitignore Shine/tools/FiestaRetailObserver
git commit -m "feat: scaffold standalone Fiesta retail observer"
```

### Task 2: Add flow lifecycle and evidence-backed endpoint ownership matching

**Files:**
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver.Core/Network/FlowTracker.cs`
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver.Core/Ownership/OwnedTcpRow.cs`
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver.Core/Ownership/EndpointOwnershipMatcher.cs`
- Create: `Shine/tools/FiestaRetailObserver/tests/FiestaRetailObserver.Core.Tests/EndpointOwnershipMatcherTests.cs`
- Create: `Shine/tools/FiestaRetailObserver/tests/FiestaRetailObserver.Core.Tests/FlowTrackerTests.cs`

**Interfaces:**
- `sealed record OwnedTcpRow(TcpEndpoint Local, TcpEndpoint Remote, int ProcessId)`
- `sealed record EndpointOwnership(int? SourcePid, int? DestinationPid)`
- `static EndpointOwnership EndpointOwnershipMatcher.Match(CapturedTcpSegment segment, IReadOnlyList<OwnedTcpRow> rows)`
- `FlowObservation FlowTracker.Observe(CapturedTcpSegment segment)` returning `FlowId`, `FlowDirection`, `Opened`, `Closed`, `Reset`.

- [ ] **Step 1: Write failing ownership tests**

Use synthetic rows only:

```csharp
var src = new TcpEndpoint(IPAddress.Loopback, 51000);
var dst = new TcpEndpoint(IPAddress.Loopback, 9030);
var rows = new[]
{
    new OwnedTcpRow(src, dst, 6212),
    new OwnedTcpRow(dst, src, 8940),
};
var ownership = EndpointOwnershipMatcher.Match(Segment(src, dst), rows);
Assert.AreEqual(6212, ownership.SourcePid);
Assert.AreEqual(8940, ownership.DestinationPid);
```

Also require one-sided and zero-match cases to return nulls rather than guessing.

- [ ] **Step 2: Write failing flow lifecycle tests**

Require stable flow ID across both directions, `Opened=true` only once, FIN closes only after both halves have observed FIN, and any RST marks `Reset=true` and `Closed=true` immediately.

- [ ] **Step 3: Run tests and verify RED**

```bash
dotnet test Shine/tools/FiestaRetailObserver/tests/FiestaRetailObserver.Core.Tests/FiestaRetailObserver.Core.Tests.csproj --filter "EndpointOwnershipMatcherTests|FlowTrackerTests"
```

- [ ] **Step 4: Implement the minimal matcher/tracker and verify GREEN**

No process-name lookup and no Windows API calls belong in Core.

- [ ] **Step 5: Commit**

```bash
git add Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver.Core Shine/tools/FiestaRetailObserver/tests
git commit -m "feat: track observer flows and endpoint ownership"
```

### Task 3: Build R1 raw capture, Windows PID resolution, PCAP persistence, and text logging

**Files:**
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver/FiestaRetailObserver.csproj`
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver/Cli/CliOptions.cs`
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver/Capture/CaptureDeviceSelector.cs`
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver/Capture/NpcapCaptureSession.cs`
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver/Capture/PcapCaptureWriter.cs`
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver/Ownership/WindowsTcpOwnerResolver.cs`
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver/Ownership/ProcessNameResolver.cs`
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver/Logging/EvidenceLogWriter.cs`
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver/Program.cs`

**Interfaces:**
- CLI: `--list-devices`, `--device <index-or-name>`, `--filter <bpf>`, `--out <directory>`.
- Default BPF: `tcp`.
- Default output: `captures/yyyyMMdd-HHmmss/`.
- `WindowsTcpOwnerResolver.Snapshot()` returns `IReadOnlyList<OwnedTcpRow>` using `GetExtendedTcpTable(AF_INET, TCP_TABLE_OWNER_PID_ALL)`.
- `ProcessNameResolver.Resolve(int pid)` returns `string?`; access/race failures return null.
- R1 output files are `capture.pcap` and `observer.log`.

Host project package references:

```xml
<PackageReference Include="SharpPcap" Version="6.3.1" />
<PackageReference Include="PacketDotNet" Version="1.4.8" />
```

and a project reference to Core. Target `net8.0-windows` with `RuntimeIdentifier=win-x64`.

- [ ] **Step 1: Implement CLI parsing and deterministic device selection rules**

`--list-devices` prints numeric index, device name, description, and friendly name when available. Auto-selection searches device text case-insensitively for `NPF_Loopback` or `loopback`; if no loopback device is found and `--device` was omitted, exit nonzero with an instruction to run `--list-devices`.

- [ ] **Step 2: Implement Windows owner-table snapshotting**

Use two-call buffer sizing for `GetExtendedTcpTable`. Convert IPv4 addresses from native DWORD form and ports from network byte order. Build exact `(local,remote,pid)` rows; do not assign roles based on configured service ports.

- [ ] **Step 3: Implement passive Npcap capture**

Open the selected device in promiscuous mode with a finite read timeout, apply the chosen BPF filter, and subscribe to packet arrival. For each captured packet:

1. write the unmodified raw capture record to the PCAP writer first;
2. parse through PacketDotNet;
3. ignore non-IPv4/non-TCP packets after raw persistence;
4. normalize TCP fields into `CapturedTcpSegment`;
5. run `FlowTracker` and ownership matching;
6. append chronological text evidence.

No injection/send API is called anywhere.

- [ ] **Step 4: Implement exact raw text logging**

Raw payload entries use uppercase two-digit hex separated by spaces. The logger must emit:

```text
13:42:18.133 FLOW OPEN id=7
4WorldManagerServer2.exe [PID 6212] 127.0.0.1:51744
  -> 3CharacterServer2.exe [PID 8940] 127.0.0.1:9030

13:42:18.134 TCP id=7 seq=123456 ack=987654 flags=PSH,ACK payload=2
01 08
```

If unresolved:

```text
? [PID ?] 127.0.0.1:51744
```

- [ ] **Step 5: Add Ctrl+C clean shutdown**

Use a cancellation token. On stop: halt capture, flush/dispose PCAP and log writers, print packet count, payload-byte count, flow count, and output directory.

- [ ] **Step 6: Build and run portable tests**

```bash
dotnet build Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver/FiestaRetailObserver.csproj -c Release
dotnet test Shine/tools/FiestaRetailObserver/tests/FiestaRetailObserver.Core.Tests/FiestaRetailObserver.Core.Tests.csproj -c Release
```

Expected: build/test PASS on Windows; Core tests also PASS on non-Windows.

- [ ] **Step 7: Commit R1**

```bash
git add Shine/tools/FiestaRetailObserver
git commit -m "feat: capture Fiesta retail TCP evidence"
```

### Task 4: Add R2 TCP reassembly with retransmission/gap diagnostics

**Files:**
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver.Core/Reassembly/TcpSequence.cs`
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver.Core/Reassembly/TcpStreamReassembler.cs`
- Create: `Shine/tools/FiestaRetailObserver/tests/FiestaRetailObserver.Core.Tests/TcpStreamReassemblerTests.cs`

**Interfaces:**
- `static int TcpSequence.Compare(uint left, uint right)` uses signed 32-bit modular difference.
- `ReassemblyResult TcpStreamReassembler.Push(uint sequence, ReadOnlySpan<byte> payload)`.
- `ReassemblyResult` contains `byte[] Emitted`, `bool GapPending`, `bool DuplicateOnly`, and `bool ConflictObserved`.
- One reassembler instance handles one flow direction only.

- [ ] **Step 1: Write failing ordered/out-of-order tests**

Require:

```text
seq 100: AA BB -> emits AA BB
seq 104: EE FF -> emits nothing, gap pending
seq 102: CC DD -> emits CC DD EE FF
```

- [ ] **Step 2: Add failing duplicate/retransmission/overlap tests**

Require exact duplicate to emit nothing; an overlapping retransmit identical to already emitted bytes emits only new suffix; conflicting overlap sets `ConflictObserved=true` but does not alter already-emitted evidence.

- [ ] **Step 3: Add wraparound test**

A segment beginning near `0xFFFFFFFF` followed by the next bytes after sequence wrap must be ordered correctly using modular sequence comparison.

- [ ] **Step 4: Verify RED, implement minimally, verify GREEN**

```bash
dotnet test Shine/tools/FiestaRetailObserver/tests/FiestaRetailObserver.Core.Tests/FiestaRetailObserver.Core.Tests.csproj --filter TcpStreamReassemblerTests
```

- [ ] **Step 5: Wire per-direction reassemblers into the runtime**

Every raw TCP payload is logged first. Reassembly output is then logged separately as:

```text
13:42:18.134 STREAM id=7 direction=A->B bytes=2
01 08
```

Gap/conflict messages are diagnostics and never suppress raw records.

- [ ] **Step 6: Commit R2**

```bash
git add Shine/tools/FiestaRetailObserver
git commit -m "feat: reassemble observer TCP streams"
```

### Task 5: Add R3 conservative Shine annotation and exact hex formatting tests

**Files:**
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver.Core/Protocol/ShineAnnotation.cs`
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver.Core/Protocol/ShineAnnotator.cs`
- Create: `Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver.Core/Text/HexFormatter.cs`
- Create: `Shine/tools/FiestaRetailObserver/tests/FiestaRetailObserver.Core.Tests/ShineAnnotatorTests.cs`
- Create: `Shine/tools/FiestaRetailObserver/tests/FiestaRetailObserver.Core.Tests/HexFormatterTests.cs`

**Interfaces:**
- `ShineAnnotation ShineAnnotator.Annotate(ReadOnlySpan<byte> contiguousBytes)`.
- `ShineAnnotation` carries `ushort? Opcode`, `string Label`, and `bool ExactKnownRecord`.
- Known opcode-name map only: `0801`, `0802`, `0803`, `0804`, `0805`, `0808`.
- No general Shine frame decoder is introduced.

- [ ] **Step 1: Write failing known-byte tests**

```csharp
var a = ShineAnnotator.Annotate(new byte[] { 0x01, 0x08 });
Assert.AreEqual((ushort)0x0801, a.Opcode);
Assert.AreEqual("NC_MISC_S2SCONNECTION_RDY", a.Label);
Assert.IsTrue(a.ExactKnownRecord);
```

For `02 08 00 02 05 00 00 07 00`, annotation may identify the leading `0x0802` opcode/name but must not claim a fixed record boundary unless the supplied exact S2S request contract is explicitly encoded in this observer test.

- [ ] **Step 2: Write failing unknown-preservation tests**

`AA BB CC` returns `Opcode=null`, `Label="UNKNOWN / UNFRAMED"`; input bytes are not mutated or consumed.

- [ ] **Step 3: Verify RED, implement map-only annotator, verify GREEN**

```bash
dotnet test Shine/tools/FiestaRetailObserver/tests/FiestaRetailObserver.Core.Tests/FiestaRetailObserver.Core.Tests.csproj --filter "ShineAnnotatorTests|HexFormatterTests"
```

- [ ] **Step 4: Wire annotation after STREAM logging only**

Example:

```text
13:42:18.134 STREAM id=7 direction=A->B bytes=2
01 08
SHINE 0x0801 NC_MISC_S2SCONNECTION_RDY
```

Unknown:

```text
SHINE UNKNOWN / UNFRAMED
```

- [ ] **Step 5: Commit R3**

```bash
git add Shine/tools/FiestaRetailObserver
git commit -m "feat: annotate known Fiesta S2S opcodes"
```

### Task 6: Add CI, packaging, README, and final verification

**Files:**
- Create: `.github/workflows/fiesta-retail-observer.yml`
- Create: `Shine/tools/FiestaRetailObserver/README.md`

**Interfaces:**
- Separate workflow from the existing C++ TW2012 workflow.
- Ubuntu job tests Core only.
- Windows job restores, tests, publishes `win-x64`, stages README + published files, and uploads `FiestaRetailObserver-Windows-x64`.

- [ ] **Step 1: Add portable Core CI**

```yaml
runs-on: ubuntu-24.04
steps:
  - uses: actions/checkout@v4
  - uses: actions/setup-dotnet@v4
    with:
      dotnet-version: '8.0.x'
  - run: dotnet test Shine/tools/FiestaRetailObserver/tests/FiestaRetailObserver.Core.Tests/FiestaRetailObserver.Core.Tests.csproj -c Release
```

- [ ] **Step 2: Add Windows build/test/publish CI**

Use `windows-2022`, .NET `8.0.x`, then:

```powershell
dotnet test Shine/tools/FiestaRetailObserver/tests/FiestaRetailObserver.Core.Tests/FiestaRetailObserver.Core.Tests.csproj -c Release
dotnet publish Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver/FiestaRetailObserver.csproj -c Release -r win-x64 --self-contained false -o Shine/out/fiesta-retail-observer
Copy-Item Shine/tools/FiestaRetailObserver/README.md Shine/out/fiesta-retail-observer/
```

Upload only `Shine/out/fiesta-retail-observer/`.

- [ ] **Step 3: Write the operator README**

Document:

```text
Prerequisite: Npcap installed with loopback capture support
FiestaRetailObserver.exe --list-devices
FiestaRetailObserver.exe --device <index> --filter "tcp" --out captures\retail-baseline
```

Explain `capture.pcap`, `observer.log`, unknown PID semantics, Ctrl+C, and that the observer is passive and independent of Shine Engine 2.

- [ ] **Step 4: Run the full local verification set**

```bash
dotnet test Shine/tools/FiestaRetailObserver/tests/FiestaRetailObserver.Core.Tests/FiestaRetailObserver.Core.Tests.csproj -c Release
dotnet build Shine/tools/FiestaRetailObserver/src/FiestaRetailObserver/FiestaRetailObserver.csproj -c Release
```

Expected: all tests PASS and Windows host builds with zero errors.

- [ ] **Step 5: Commit CI/package/docs**

```bash
git add .github/workflows/fiesta-retail-observer.yml Shine/tools/FiestaRetailObserver/README.md
git commit -m "ci: package Fiesta retail observer"
```

- [ ] **Step 6: Runtime acceptance on the retail machine**

Run `--list-devices`, select the Npcap loopback device, start observer, then start the known-good retail stack and enter the game. Acceptance evidence is:

```text
capture.pcap exists and grows
observer.log contains raw TCP payloads
01 08 is visible and annotated as 0x0801
multiple retail S2S flows are distinct by four-tuple/flow id
resolvable connections show actual PID/executable names
unknown ownership is printed as unknown, never inferred
Ctrl+C flushes both files cleanly
```

Use that baseline capture for the first retail-Character vs reconstructed-Character comparison.

## Self-review result

- Spec coverage: R1 raw capture/process attribution, R2 reassembly, R3 conservative annotation, CLI/device selection, error behavior, packaging, and runtime acceptance are each assigned to a task.
- R4 client decryption is explicitly excluded as specified.
- No placeholder/TBD work remains.
- Core/runtime interface names are consistent across tasks.
- No task depends on Shine Engine 2 code or a hard-coded retail port list.
