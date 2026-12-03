# GitHub issue review — 2026-11-23

## Latest matching update — M27C160

The owner-requested [lower-byte matching rule](EPROM_AUTO_ID_REAUDIT_20261203.md)
now accepts20/B1 on M27C160 DIP-42 regardless of upper bytes, retaining raw words.
Earlier universal upper-byte-zero statements are superseded by the1992 SGS
source finding and this policy.2020/B1B0 remains unmatched because its lower
byte isB0. Programming is unchanged; early/later pulse specifications differ.


## Re-audit correction — 2026-12-03

The [new audit](EPROM_AUTO_ID_REAUDIT_20261203.md) supersedes the earlier
M27C800 interpretation below: ST Table4 documents mirrored signature bytes,
so `2020/B2B2` is valid for M27C800. Its catalogue matching is now corrected
locally, with raw words preserved. M27C160 `2020/B1B0` remains unresolved.
The contributor reports the same symptoms through two independent transport
paths; a bridge-specific explanation is not established. Issue8 remains closed
with a new comment; no issue state/comment changes were made by this audit.


## Authorized closure — 2026-12-02

Issue8 was closed as **not planned / unsupported setup**, with the approved
[comment](https://github.com/ashurbanipal-labs/lt48uxp/issues/8#issuecomment-7352994046).
The cause remains unresolved; this is not a fixed-behavior claim. Only built-in
LT48UXP USB is currently tested and supported. Further tracing of the external
FX2-to-LPT/AR48 setup requires the running bridge firmware, preferably raw USB
request/reply captures. Posted body and CLOSED/not_planned state were verified.
Earlier open-state statements below record the investigation before closure.

## New open issue8 — 2026-12-02

[Issue8](https://github.com/ashurbanipal-labs/lt48uxp/issues/8) reports nonzero
upper ID bytes on M27C160/M27C800 and a40-pin part named M27C4000. It is not
resolved by the prior release. The [software trace](EPROM_AUTO_ID_ISSUE8_TRACE.md)
executes verified FX2 sampling plus actual C decoding in92 cases and original
Windows request/packing in23 cases, without reproducing duplication. Exact
running patched-bridge bytes and raw request/reply pairs remain unavailable;
no bridge/hardware fault has been established. A raw-capture helper is prepared,
not hardware-run. No production fix, release or issue message in this follow-up.

## Published resolution — 2026-12-02

Release [v0.1.0-test.20261202.1](https://github.com/ashurbanipal-labs/lt48uxp/releases/tag/v0.1.0-test.20261202.1)
contains the Auto-ID and EPROM contact fixes described below. All seven assets
were downloaded and SHA256-verified. Issue7 received the
[release/retest comment](https://github.com/ashurbanipal-labs/lt48uxp/issues/7#issuecomment-7343296183)
and was closed as completed; both were verified. Intel27128A/B passed live
ID/contact and delayed Auto-ID without Comm Test; M27C160/40-pin qualification
is offline. Other issues were unchanged. The earlier investigation text below
records the prepublication state. See [release report](INSTALLATION_SOURCE_RELEASE_2026-12-02.md).

## Issue7 investigation and local fixes — 2026-12-02

[Issue7, Auto-Id watchdog](https://github.com/ashurbanipal-labs/lt48uxp/issues/7)
reports repeat Auto-ID failure that temporarily disappears after communication
testing, invalid IDs/cross-family matches, and reading an empty EPROM socket.
All issues were rechecked;7 and3 are open, the others remain closed. No GitHub
comments, closures, release or upload were made in this investigation.

### Confirmed and fixed locally

- Auto-ID's private transport never initialized the FX2 watchdog. It inherited
  state left by earlier operations, explaining the dependency on a recent Comm
  Test. Before each complete Auto-ID exchange, including finalization, it now
  sends the original no-reply USB21/10 watchdog configuration for ten seconds.
  Configuration timeout/short write stops the operation; finalization renews
  independently. No watchdog bytes are sent to the 80C32 command stream.
  Logical exchange/progress counts retain their prior meaning; physical OUT
  transfer counts now include the watchdog writes.
- The old EPROM Read worker bypassed the common GUI contact initializer.
  The earlier "all normal GUI paths" claim was too broad. Both dispatch paths
  now call one shared initializer on the same handle. Failed contacts prevent
  Read arming; required masks come from the selected definition. Fixture
  bypass is captured in the prepared Read request and visibly reported.
  Missing profiles stop the operation, rather than silently skipping the gate.
- Execution-to-catalogue conversion previously accepted manufacturer00/FF/FFFF.
  It now returns NOT_FOUND for these invalid/floating manufacturer signatures,
  preventing raw00/61 from becoming a PIC match or00/00 becoming catalogue-wide
  candidates. Manual selection and its operation workflow remain available.

### EPROM identity audit follow-up

See the historical [audit](EPROM_IDENTITY_AUDIT.md) and current
[acquisition resolution](EPROM_IDENTITY_RESOLUTION.md). The production C/GTK
route now requires verified BYO idle FPGA loading on its owned handle, refuses
ambiguous 40-pin signature voltage until JEDEC/ROM layout is selected, and uses
an authored 42-pin word profile with VPP=VCC=5 V for M27C160. Shifted insertion,
inter-attempt reset/A0 setup and cross-pin-count candidates are also corrected.
The final offline suite passes 120 resource/fault cases, four actual GUI workers,
2,752 structural FPGA pad checks and existing owner/core/44 legacy regressions.
No ID is rewritten. The contributor's actual20/B0 result has not been physically
retested; the user has no M27C160 and explicitly requested offline completion.
Issue7 has not been closed or updated on GitHub, and no new release was made.

### Offline verification and scope

- Production C/GTK/CLI and the native/GTK test targets build under the serial
  default1GiB guard.
- Native owner tests require a renewed watchdog before each request and pass
  startup/arming/probe/signature/finalization/release and progress checks.
  Three invalid manufacturer values are rejected. Timeout and short writes at
  watchdog configuration prevent signature reads and still finalize/release.
- Actual GTK worker tests with mocked hardware:20existing mutating cases and
  five legacy AMD Am27C128 Read cases. Pass/bypass reaches the arming boundary;
  mismatch/timeout/cancel never reaches it. Pin-specific failure and fixture
  warning messages are retained, and handles close. The successful contact
  case deliberately stops at mocked Read arming; it does not claim physical
  reading or new device qualification.
- An initial added GUI fixture lacked its required output path and failed
  before hardware setup; that fixture was corrected and the final run passed.
  This was not a production contact failure or a hardware test.

Receipt: `docs/data/autoid_eprom_contact_20261202.json`; logs under
`analysis/autoid-eprom-contact-2026-12-02/` and referenced guarded runs.
No hardware, firmware upload, source device admissions or hardware marks.
Published release remains20261130.1; these corrections require a new release
for external testers. The local desktop executable was rebuilt.

**Authorized issue3 reply, 2026-11-30:** Posted the user-previewed PD3/S3
adapter explanation, prefixed exactly “Hopefully this helps:”. It identifies
the functional DB25 pin15 correspondence and polarity, retaining the older
AR48/internal-wiring and exact EPROM-caller limitations.
[Posted comment](https://github.com/ashurbanipal-labs/lt48uxp/issues/3#issuecomment-7277662694).
Verified the posted body and that issue3 remains OPEN, as explicitly requested.

**Publication update, 2026-11-30:** The fixes below are now in
[v0.1.0-test.20261130.1](https://github.com/ashurbanipal-labs/lt48uxp/releases/tag/v0.1.0-test.20261130.1).
All seven downloads and the tag target were verified. Issues6 and2 received
release/retest comments and were closed as completed;3 remains open.
See [release verification](INSTALLATION_SOURCE_RELEASE_2026-11-30.md).
The local-only/open-state statements in the investigation below record its
pre-publication state.

## Follow-up and local fixes — 2026-11-30

Reviewed all issues and current comments. Issues2,3,6 are open;1,4,5 remain
closed. No comments, closures, uploads or hardware transactions were made.
The changes below are local and are not in release20261124.1.

### Issue6: long serial-memory read watchdog

Confirmed: the Page owner starts a ten-second bridge watchdog, but its raw
read loop previously did not renew it. Increasing that constant only postpones
failure on a sufficiently slow bridge or larger memory.

`serial_page.c` now renews a bounded ten-second watchdog before each complete
block command. A cached renewal uses the existing original queued control08,
flushed outside the compact interpreter. This queued08 is not USB command08
and does not become a byte sent to the target MCU. Renewal occurs before the
block header, never between its header, payload and reply. Short-transfer,
timeout and cancellation rejection remain active; a failed renewal stops
further payloads and invokes the existing cleanup path. The extra exchanges
can add overhead; no new throughput claim is made. A block taking longer than
ten seconds still times out, intentionally. Compact source-specific waits
remain separate.

The original read command, applet, address progression, pin/voltage setup and
data bytes are unchanged. These are host timeout corrections, not new device
admissions or an analogue/hardware qualification.

### Issue2: LED test after communication test

Confirmed: each LED call previously created a new transport session without
initializing the watchdog retained by the FX2 from an earlier operation.
`lt48_programmer_set_indicators()` now installs a fresh five-second watchdog
before its LED queue. This also fixes direct CLI/API use. USB transfer timeout
and bridge watchdog are separate limits.

The GTK test now finishes with Good/green on success, Error/red on failure,
and all LEDs off on cancellation. Cleanup does not erase the original error.
No socket, DAC or nonvolatile/security commands were added.

### Issue6: MX25L8005 versus MX25L8006E identification

The premise that these two names must produce different IDs is incorrect.
Macronix AN0055 Rev4, table3-1, lists the same manufacturer C2, electronic ID13
and RDID C2 20 14 for both. An ID check therefore cannot distinguish them.
See [Macronix migration note, Device ID table](https://www.macronix.com/Lists/ApplicationNote/Attachments/1991/AN0055V4-Migrate_to_MX25L1606E_and_MX25L8006E-0118.pdf).
The PDF's table caption/command label is inconsistent, but the equality of
the two columns is explicit; this finding does not depend on that label.

Dataman13.10 MX25L8005 is class2043/D84, with a GETID procedure and downloaded
ID worker. The C owner invokes its existing ID comparison before raw reads,
using expected C2/13 and Abort/Retry/Ignore. A targeted native regression
confirmed matching-ID success, a different manufacturer stopping before any
array payload, and explicit Ignore continuing after a different device ID.
No ID-check code was removed or bypassed. The same-ID finding alone does not
establish that every command or configuration option of the two parts is
interchangeable.

### Issue3: custom FX2 approval

The contributor reports locally setting `verified_owner_image=1` to use a
custom USB-to-LPT bridge. That flag means recognized original bytes, so this
work does not adopt the change or disable validation.

A reasonable extension is an explicit, exact-image SHA256 approval stored in
user configuration and consumed by both CLI and GUI. It must keep
user-approved/custom provenance distinct from verified-original provenance,
validate the parsed image rather than trust its filename, and retain HEX
address/overlap/CPUCS checks and target selection. A filename containing a
digest is not itself approval or proof of protocol compatibility. This is a
proposed feature, not a confirmed loader bug or an implemented change here.
The contributor's firmware bytes remain unavailable for protocol auditing.

### Verification

- Guarded production C/GTK/CLI builds passed.
- Native HEX/LED regression: eight LED masks with watchdog-first packet
  validation, exclusivity, invalid state, timeout and short-transfer rejection.
- Actual GTK worker, mocked hardware: success/failure/cancellation final LED
  masks and statuses; existing workspace/preflight tests passed.
- Shared Page owner, selected D29:14 aliases,25 cases. The fake transport
  charges600ms per read block, enforcing watchdog expiration independently;
  whole reads exceed ten seconds. Renewal failure prevents the second payload
  and leaves caller data unpublished. Existing data/preservation/fault cases pass.
- MX25L8005 D84:9 aliases,3 targeted cases. The full1MiB read charges6ms per
  256-byte block, totaling24.576 simulated seconds, and passes. Different-ID
  rejection and explicit Ignore pass. This is an offline protocol model, not
  contributor hardware reproduction.

Receipt: `docs/data/github_followup_20261130.json`; logs in
`analysis/github-followup-2026-11-30/` and the referenced guarded-run directories.
The first test runner attempt could not find `xvfb-run`; the same hidden GTK
test subsequently passed on the existing X11 display. No software installation
or resource-limit relaxation was needed. Desktop executable rebuilt; restart
the application to use it. Support membership and hardware qualification marks
are unchanged. Issues remain open pending publication and contributor retest.

## Earlier reviews

**Deeper EPROM follow-up, 2026-11-24:** The retained earlier AEC and13.10
EPROM block workers use USB04/47/40 controller-response bytes, matching the
Linux shared comparison-plan command sequence. Separate USB48/0A/0B paths
sample PD3 for ordinary operation results. Original rapid-EPROM applet
execution passed1,024 controlled result/retry cases. The D40003→02 mismatch
handshake is a candidate producer of the separate status, but its physical
connection to PD3 remains unproved. The contributor's exact EPROM caller is
not yet reproduced. See [expanded evidence and boundaries](FX2_PD3_OPERATION_CHECK.md).
No hardware traffic, production change or GitHub reply.

**2026-11-24 PD3 follow-up:** The contributor clarified the requested cross-check
and that VirtualBox6.1 needs no fix. A [bounded operation check](FX2_PD3_OPERATION_CHECK.md)
confirms0A write-and-status/0B status methods and ordinary0B operation callers,
including Linux serial-page use. No08 direct writer in the retained13.10
fixed-header census; olderXP EPROM call sites and physicalPD3 remain unresolved.
No source changes or reply posted.

**Authorized closure update, 2026-11-24:** Closed
[#5 missing core.c](https://github.com/ashurbanipal-labs/lt48uxp/issues/5#issuecomment-7126764932)
and [#4 pin check](https://github.com/ashurbanipal-labs/lt48uxp/issues/4#issuecomment-7126766035)
as completed, with comments linking release20261124.1 and requesting retest.
Both CLOSED states were verified. Issues2 and3 remain OPEN. Earlier review
and local-only/publication statements below are historical.

**Local implementation follow-up:** Issue4's missing shared gate has now been
addressed in C/GTK, including normal/alternate checking, default-on enforcement
and an explicit session-only fixture override. See
[Socket contact checking](SOCKET_CONTACT_CHECK.md). The existing public release
is unchanged and issue4 has not been commented on or closed by this work.

**Local self-test follow-up:** Standalone echo and empty-socket digital tests
are now implemented in C/CLI/GTK. Physical runs passed260echo comparisons and
672pin comparisons across14patterns, with successful socket cleanup. See
[Hardware self-test](HARDWARE_SELF_TEST.md). Analogue voltage/driver strength
and complete Windows Self Test are still outside this implementation. The
public release and issue comments are unchanged by this follow-up.

**Subsequent authorized follow-up, 2026-11-23:** [#1 was closed with a release/retest comment](https://github.com/ashurbanipal-labs/lt48uxp/issues/1#issuecomment-7109826394). [#3 received a reply](https://github.com/ashurbanipal-labs/lt48uxp/issues/3#issuecomment-7109827565) describing original firmware08/0A/0B and PD3 evidence, the unresolved physical signal, and transfer evidence needed for the VirtualBox report; it remains open. No hardware-manual or internal-analysis references were included in the reply. The original review below records the state before these actions.

Reviewed all four issues and their comments against the current production code
and the published `v0.1.0-test.20261123.1` source. All four issues are still open
on GitHub. This review did not post comments, close issues, change production
code, access hardware or change the release.

| Issue | Already delivered | Work still warranted |
| --- | --- | --- |
| [#1](https://github.com/ashurbanipal-labs/lt48uxp/issues/1) Edit changes main workspace | Workspace-preservation fix and repeated open/close regressions are in the November release. | Contributor retest; no additional defect shown by the issue. |
| [#2](https://github.com/ashurbanipal-labs/lt48uxp/issues/2) disabled hardware test | Executable LED-only Self Test and CLI `programmer leds` are in the release. | Full pin/DAC/parallel self-test remains explicitly unavailable. LED request is addressed; do not describe this as a complete hardware diagnostic. |
| [#3](https://github.com/ashurbanipal-labs/lt48uxp/issues/3) FX2 loader | Extended-address HEX parsing, equivalent-image recognition, visible GUI errors, saved image import and CLI initialization fallback are in the release. | Contributor's distinct 5,322-byte image is still unavailable for audit. Latest comment also reports a custom AR48 bridge and a VirtualBox transfer problem, discussed below. |
| [#4](https://github.com/ashurbanipal-labs/lt48uxp/issues/4) pin-check and echo | Contact-check implementations already exist for particular operation owners. | Shared insertion-check coverage and an explicit communication/echo diagnostic need further work. The blanket claim that command47 is absent is incorrect; complete coverage is not established by these implementations. |

## Highest-priority follow-up: contact-check coverage and echo

There are three separate command namespaces: USB bridge commands, queued bridge
subcommands, and resident 80C32 commands. Resident `47 AA 55` checks contacts;
USB command47 is a different block-transfer handler. Searching for the byte47
alone cannot establish insertion checking.

- `c/src/protocol.c` includes the resident check and twelve-byte capture in the
  Dataman M0 read branch, with explicit contact-response validation.
- `NewDeviceLib/sources/pic-common/source_contact_capture.h` implements normal47
  and alternate05 contact capture; `source_transport.c` decodes masks and restores
  the selected FPGA. These are existing owner-specific workflows.
- `c/include/labtool48/labtool48.h` explicitly makes contact decisions a caller
  prerequisite for normal PAL/PALCE entry. That contract is not proof that every
  normal GUI owner performs the check.

Next implementation should map each GUI operation owner to its original
insertion-check policy, required masks, alternate-check resources and failure
handling. Reuse existing capture/decoding; preserve required FPGA reload and
cleanup. Do not add an unconditional47 to every operation or claim universal
coverage based on the existing branches.

The original host communication check was already analysed: resident4C echoes
55, AA, 00 and FF, using the corresponding byte-read method. Its mismatch paths
were exercised against original host execution (documented in
`DATAMAN_1310_HOST_ANALYSIS.md`, section “original communication check executed”).
The present transport/session code does not expose that sequence as a normal
standalone communication diagnostic. This is a compact candidate for a C API,
CLI and GUI diagnostic, followed by selected initialization integration where
supported by the original sequence. Echo verifies communication; it does not
prove socket contacts, supply accuracy or safe programming.

## New #3 comment: custom AR48 bridge, PD3 and VirtualBox

[Contributor comment, 2026-11-17](https://github.com/ashurbanipal-labs/lt48uxp/issues/3#issuecomment-6955159957)
reports a patched FX2LP bridge for an older AR48, manually loaded with fxload.
It reports direct-Linux success but corruption for a long USB2C transfer under
VirtualBox6.1. It also asks about bridge08/0A/0B and a pulled-up PD3 signal.

Existing original-firmware evidence partly answers the PD3 question:

- Original13.10 USB08 at06D7 forwards a byte stream through031E, checks normal
  ready handshake, and stops early if IOD.3 is low or the timeout flag is set.
- USB0A at0756 sends its selected byte through031E, waits for ready and samples
  IOD.3 into its reply. USB0B at0772 waits for ready and samples IOD.3.
- Existing byte-pinned evidence and status-path execution cover0B/0C; the
  physical board signal supplying IOD.3 remains unresolved. These commands are
  not evidence that PD3 can safely be tied high in a replacement bridge.

See `Labtool48_HW_manual/cypress-80c32-link.md`, the owned
`analysis/fx2-listing-03ec-0800.log` and `tools/audit_fx2_status_diagnostic.py`.
This review reused the existing listings and receipts rather than rerunning
sealed chip qualifications. It does not establish equivalence of the
contributor's patched firmware or its hardware wiring.

The VirtualBox report needs a reproducible transfer transcript: requested and
actual lengths/endpoints, timeout/result, affected2C payload and bridge version.
No VM-specific fix is established by the comment. Arbitrarily splitting queued
commands could change framing; it should not be used as an unverified fix.
The actual patched firmware bytes are also needed for compatibility review.

---

# GitHub contributor findings — 2026-10-29

Local implementation and offline regression results for the three open issues
in `ashurbanipal-labs/lt48uxp`. No issue comments, closures, remote pushes or
release uploads were made. No physical programmer was accessed.

| Issue | Finding | Current result |
| --- | --- | --- |
| [#1: Main windows change after edit](https://github.com/ashurbanipal-labs/lt48uxp/issues/1) | Toolbar Edit switches the hidden main notebook to Buffer before opening its auxiliary editor. Closing the editor leaves the operator on a page without the device command row. | Fixed: Edit preserves the current workspace; repeated Done, window close and reopen are regression-tested across three pages. |
| [#2: hardware test button disabled](https://github.com/ashurbanipal-labs/lt48uxp/issues/2) | The button was a deliberately disabled placeholder with no execution handler. | Added an executable LED-only test in normal Self Test and a CLI `programmer leds` command. Legacy unimplemented pin/DAC/parallel options are disabled and explicitly labelled. Full hardware self-test is still unavailable. |
| [#3: FX2 resource format/loading](https://github.com/ashurbanipal-labs/lt48uxp/issues/3) | Parser rejects standard extended-address records; firmware recognition depends on original record partitioning; GUI loading errors fail to update the normal status; no persistent normal-user import or CLI initialization fallback. | Parser, image recognition, visible errors, saved import and CLI fallback implemented. The contributor's distinct 5,322-byte firmware remains unqualified until its bytes are supplied. |

## FX2 details and remaining evidence

Type-02 segmented and type-04 linear address records are decoded, never sent
as USB writes. Resulting data addresses must fit the 16-bit FX2 space. Data
records up to 255 bytes are split into at most 16-byte writes. Checksums, EOF,
non-overlap, arithmetic bounds and exclusion of CPUCS remain enforced.

Recognition uses one of the two already audited memory-image hashes. It no
longer requires the vendor's exact HEX line lengths and record count. An
owner-local 64-byte-line reconstruction, with type-04 metadata and explicit FF
holes, produces the same known memory digest and passes preparation. No new
firmware hash has been admitted by this change.

The contributor reports 333 records and a 5,322-byte image with SHA-256
`116e8163a45101e303ef4854b5f368450ae970d8ecdec7f54dc2775a3776ba2a`.
The user does not possess the file and suspects it came from XP software.
That origin is unconfirmed. Four simple padding reconstructions of the owned
older image do not match this digest. The archived Stefan XP material contains
80C32 flash/RAM and identity EEPROM dumps, not this FX2 HEX image. The available
software installers there are UXP 14.30. These observations do not establish
the contributor's firmware behavior; its actual bytes are still required.

Import a known owner image through **Options → Search Machine → Import FX2
HEX…**, then Refresh and select the target. The saved path is
`$XDG_CONFIG_HOME/labtool48uxp/fx2-firmware.hex`, normally
`~/.config/labtool48uxp/fx2-firmware.hex`. `LABTOOL48_FX2_FIRMWARE` takes priority.
Manual paths remain in developer Hardware Debug. Nothing is redistributed.

CLI initialization accepts `--fx2 OWNER.hex`, also checking the environment or
saved default. It first attempts readiness; a running bridge is not reloaded
based on PID alone. If readiness fails, the existing loader still validates
that the selected target is the supported firmware-load descriptor. After a
successful load it explicitly requests re-enumeration and another initialize;
no pending LED/device operation is reported as executed.

## LED diagnostic scope

Portable C `lt48_programmer_set_indicators` uses the resident `40 mask`
controller command: Busy=1, Error=2, Good=4, off=0. The existing queued framing
is reused. Resident command40 updates only the F838 shadow's LED bits6:4;
other bits remain preserved. Prior operation evidence identifies Busy/Error/Good
and includes the user's observed Good-on/Busy-off result.

The public owner requires a claimed, ready, idle transport and rejects armed
or active device operations. It sends no FPGA/app-let uploads, DAC/pin commands,
identity reads or security writes. GUI execution cycles each LED for 500 ms,
then attempts off, including failure/cancellation paths. Transfer failure is
reported and invalidates readiness. The user must confirm visible LEDs; an ACK
is not evidence that the lamps work. Full socket-pin, DAC, parallel-port,
serial-number and stand-alone applet/bitstream diagnostics are not delivered
by this LED test.

## Verification

- Valid extended addressing, equivalent memory digests, 255-byte data records,
  and known-image repacking pass.
- Unknown images, out-of-range/overflowing addresses, CPUCS writes, overlapping
  data, missing EOF and malformed metadata are rejected.
- All eight LED masks have exact endpoint framing checks; exclusive-use,
  readiness, short transfer and timeout cases are covered with injected I/O.
- CLI mocks cover running bridge/no reload, cold load/re-enumeration, unknown
  image rejection, LED dispatch and ambiguous target rejection.
- GTK tests cover three main pages, repeated editor Done/window-close/reopen,
  and LED preflight. Windows are not presented by the fixture; no screenshot
  or physical USB test is claimed.
- Rebuilt CLI/GUI and the core regression pass under the serial 1 GiB guard.

Local logs: `analysis/github-contributor-fixes`; machine-readable receipt:
[data/github_contributor_fixes.json](data/github_contributor_fixes.json).
Device admissions and operation profiles are unchanged: 15,768 union names,
NewDeviceLib 1.0.710, 44 deferred Dataman entries. Earlier immutable device
qualification archives are preserved; only current inventory build provenance
is refreshed for this software-maintenance build.
