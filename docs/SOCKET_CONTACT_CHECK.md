# Socket contact checking

## EPROM Auto-ID correction — 2026-12-05

Auto-ID now checks both contact rows from its existing resident `47 AA 55`
scan before applying any signature voltage or reading IDs. Previously it used
only the union of the rows to infer package size, allowing missing individual
contacts to go unnoticed. The native C owner now stops on gaps in either row
within the detected package span; GTK names the affected **ZIF pins** and asks
the operator to check seating and adapter wiring. It does not silently retry.

This generic check precedes identification and cannot know a part's NC pins.
A legitimate NC pin can therefore cause a warning. The existing explicit
**Options → Socket contact check → intentional fixture override** also applies
to Auto-ID; it is captured for each request and bound into its native execution
confirmation. Results label the bypass. Empty sockets, placement checks,
resource validation and final cleanup are still enforced. A scan cannot detect
missing pins outside its inferred package extent or establish continuity beyond
an adapter. Device-specific selected-device checks remain separate.

A successful scan with no contacts now returns distinct `LT48_SOCKET_EMPTY`,
not `LT48_NOT_FOUND`. GTK says **“socket empty — no device contacts detected”**;
an actual missing USB programmer continues to report “programmer not found.”
Timeouts are not interpreted as empty sockets, and cleanup failures remain
visible even when the primary result was empty or a contact mismatch.

Verification: 109 native Auto-ID cases, native owner checks, ten actual GTK
worker cases and the core regression executable passed under the resource
guard. The contributor's first-six-byte contact patterns reproduce a missing
ZIF27 and intact 42-pin package; tests also remove each interior contact on
both rows, inject capture timeout, and verify fixture-policy digest binding.
No ID read or voltage-setting command occurs on those rejected-contact cases.
The real UXP empty-socket run returned twelve zero bytes, no signature attempt
or USB09 sample, successful finalizer and released interface. Initial transport
initialization timed out; loading the already-verified bridge firmware into
volatile RAM restored communication. No nonvolatile programmer change was made.
This correction is included in test.20261205.1. The earlier analysis directory
and resource-guard logs are retained in the private research workspace. This
public repository includes the authored tests; matching vendor resources must
be supplied separately. No device support counts changed.

**Correction, 2026-12-02:** The earlier coverage claim omitted the separate
legacy `execute_read_worker`, used by EPROM Read. The shared gate covered the
normal operation worker, but this older Read path initialized and armed the
programmer directly. Therefore the November30 release can read an empty
socket through that path. This was an implementation omission, not intentional
EPROM policy. The local worker now uses the same contact initializer before
arming, captures the fixture override in its prepared request, and retains
pin-specific failure/cleanup reporting. Five actual legacy EPROM Read worker
tests cover pass, mismatch, timeout, cancellation and explicit fixture bypass;
the prior20mutating GUI cases also pass. No physical commands were issued.
The EPROM Read correction was included in test.20261202.1. See [issue7 investigation](GITHUB_CONTRIBUTOR_FINDINGS.md).

2026-11-23. Implemented in the local C/GTK application. The existing GitHub
release has not been replaced by this work. Restart the desktop application
for the rebuilt executable and library.

## Operator behavior

Socket contact checking is **enabled by default**. Normal GUI operations use a
shared initializer on the same claimed programmer handle, before the device
operation owner is called. This covers the 50 initialization sites in the normal
operation worker and its phase helpers, including Program, Over Program, Erase,
Secure, configuration operations and functional tests, as well as reads/checks
dispatched through that worker. The separate legacy EPROM Read worker was
added to the shared gate on2026-12-02, as explained above.

The selected definition's pin code supplies required, prohibited and auxiliary
contact masks. Device identification is separate: a missing electronic ID does
not choose the device or substitute for the insertion check.

Before scanning, the check clears the socket controls through resident49 and
loads the verified idle FPGA. It does not assume that the previous device left
a suitable FPGA configuration. The normal route sends resident `47 AA 55` and
captures twelve bytes. Definitions selecting the alternate route use the exact
previously audited 476-byte B000 helper and resident05 instead.

Missing or unexpected contacts stop dispatch. The GUI reports **ZIF pin numbers**;
these are not package pin numbers when an adapter is involved. A timeout, short
transfer, cancellation, unknown runtime payload or failed cleanup also stops the
operation. Correct seating, orientation or wiring, then prepare the operation
again. No automatic Ignore or retry-to-program action is taken.

Contact scans and FPGA/helper transfers can change volatile programmer state.
A separate noncancellable finalizer runs after an attempted scan, even if the
primary transport session failed. The subsequent device owner performs its own
normal resource setup. This path does not read/write unit security identity,
licensing EEPROMs or nonvolatile programmer firmware.

## Fixture override

Open **Options → Socket contact check…**. Select
**Bypass socket contact check — intentional fixture override**, then **Apply**.
The dialog warns about bad-contact programming. Cancel/window close leaves the
previous setting unchanged. Changing the setting invalidates prepared operations.
It cannot be changed while an operation is running.

The override is captured with the prepared request. Preparation and operation
results explicitly say **SOCKET CONTACT CHECK BYPASSED**. It applies only to the
current application session; a new application starts with checking enabled.
Project/session loading does not silently restore a disabled check.

This bypass skips the new shared socket gate. Device-specific checks already
inside an engine, resource admission, voltage limits, ID decisions, verification
and cleanup remain active. It is not a universal disable-all-safety switch.
A socket scan cannot establish continuity beyond an intervening fixture or prove
that every contact will remain good throughout a later operation.

## Bring-your-own runtime and existing caches

Both payloads are checked by SHA-256 before any scan I/O:

- Idle FPGA, 2,778 bytes:
  `1605d610bc48dc5a3878d0633eaaf3473bc01cedbfcf1cff0409d33ad08f0bab`.
- Alternate dispatcher, 476 bytes:
  `6c298f402055ea4fd0c90a728992a09062bbc05964d47b3e9e463da9732af788`.

Neither is bundled with the application. The alternate helper can be extracted
from the owner's original Windows executable. The importer stores only the
verified helper as `contact-dispatcher.bin` in the private cache and preserves
it on reimport; it does not copy the executable. An unknown helper is rejected.

Older caches lack this newly imported helper. Ordinary normal-route definitions
still work with their existing verified idle object. Alternate-route definitions
stop during offline preparation until the helper is supplied. Use the database
manager to import the original resources/runtime into a **new** cache and select
it. Do not overwrite an existing cache or copy unrelated applets into it.
The Dataman13.10 corpus contains six alternate pin-map resources, all in
`GA_____.rez`; that is a resource count, not a six-device support count.

## Evidence and verification

The unchanged mask/capture implementation is reused from prior original-host
instruction comparisons:

- Mask builder/acceptance: 102 applet contexts and 180 compact contexts;
  10,812 and 19,080 acceptance cases respectively.
- Normal/alternate capture: 28 original-host/C comparisons.
- The current header hashes match those receipts; earlier qualification
  archives were not modified or rerun.

Current checks include:

- Every one of 48 missing-contact positions, an empty socket, unexpected
  contacts and auxiliary-sample acceptance.
- Exact idle/helper upload bytes and framing; normal25/alternate35 endpoint
  transfers, with timeout and short-transfer faults at every transfer.
- Cancellation and exclusive-use rejection; corrupted idle/helper rejection.
- Twenty actual GUI mutating dispatch cases: Program, Over Program, Erase and
  Secure, each with pass/mismatch/timeout/cancellation/fixture bypass.
  The device-owner function is not called after a failed check.
- Actual settings dialog default, window-close and Apply behavior, warning text,
  invalidated preparation and enabled-by-default fresh state. Cancel uses the
  same window-destroy path as closing the dialog.
- All six alternate source pin maps prepared from a valid isolated helper cache;
  the old cache fails closed. Cache/helper corruption is rejected.
- Actual cache import, verify and reimport of a one-device private fixture with
  the owner's original runtime; the helper digest is unchanged and no executable
  is retained. This is not a repeated audit of the entire vendor installation.
- The existing 116 prepare/dispatch regressions, core tests and UI regressions.

The tests use injected or blocked USB. **No physical programmer commands were
sent for this work.** This establishes the software gate and its failure paths;
it does not establish measured socket waveforms or physical-contact accuracy
on a particular unit/adapter. The reusable-mask evidence comes from Dataman13.10;
this is not a fresh audit of every historical Windows host version.

Machine record: [socket_contact_check.json](data/socket_contact_check.json).
No device memberships, operation profiles or hardware qualification marks changed.
The native public API also exposes this shared check for callers; direct users
of lower-level device engines remain responsible for their documented contact
policy. This change does not silently alter those engine contracts.
