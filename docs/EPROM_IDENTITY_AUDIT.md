# EPROM identity detection audit — 2026-12-02

> Historical audit snapshot. The implementation that resolves its three software
> gaps is documented in [EPROM identity acquisition resolution](EPROM_IDENTITY_RESOLUTION.md).
> Mandatory BYO idle loading, explicit 40-pin layouts and the corrected 42-pin
> word profile now pass offline qualification. The text below records the
> pre-resolution state; it is not the current implementation status.

## Conclusion

**Auto-ID is not yet a generally reliable EPROM identification facility.** Its
six pin-count recipes match the original Dataman 13.10 tables, but pin count
alone does not determine the electrical pinout. There are also missing setup
preconditions. These limitations are separate from manually selected device
Read/Program workflows and from the selected-device contact check.

This audit was offline. No programmer commands, firmware uploads, device
operations, GitHub comments or release uploads were performed.

## Findings and local corrections

| Finding | Evidence | Disposition |
|---|---|---|
| Shifted insertion could select the right package size but apply its rails at the wrong positions | Windows detects the first occupied half-position and rejects upward insertion; C previously retained that position but used only the span | C now rejects a first half-position other than one before any signature routing or voltage commands; observation-to-catalogue conversion also rejects it |
| Address-pattern retries omitted the original reset | Original `0043C9D2` calls `0043D5E0`, whose payload at `009F8AD4` is `49 AA 55`, after every ID pair | Restore reset between attempts; the independent finalizer supplies the last reset. A reset failure prevents the next attempt |
| A0 was not explicitly restored before another manufacturer sample | First resident47 leaves zero line states; device-ID sampling subsequently raises A0; reset49 releases channels | Explicitly drive A0 low before each manufacturer sample, then high for the device sample |
| A completely floating 16-bit manufacturer could end retries early | Original tests zero and FF; FFFF is also invalid for this detector | Retry FFFF where alternative patterns remain; existing invalid-signature rejection still prevents catalogue admission |
| Matching treated measured socket span only as a score | Exact `20/B0` matched the catalogue's 32-pin M29F002 despite a 42-pin observation | EPROM-execution matching now requires a resolvable, equal carrier/socket pin count and category zero, the original dialog's default memory category. Generic manual ID ranking retains its optional hints |
| Completion wording could imply a successful identity despite zero candidates | GUI always said “best match selected” | Report compatible candidate count; zero candidates asks for manual selection. Rejected sampled signatures retain raw IDs in the failure message |

Earlier local fixes already renewed the private transport watchdog and rejected
manufacturer `00`, `FF` and `FFFF` before ranking. They did not correct acquisition.
No device ID was guessed, rewritten or rounded to a nearby known value.

Category zero includes flash and EEPROM as well as EPROM. This is deliberately
not a claim that catalogue category distinguishes all electrical protocols.
Equal IDs and equal pin counts can still leave multiple candidates; candidates
must be checked against the physical part marking. Contact-span inference does
not prove all contacts are good or distinguish every package/adapter wiring.

## The three reported devices

### MX27C4100: wrong 40-pin recipe

Macronix PM0197 explicitly distinguishes ROM-compatible MX27C4100 from
JEDEC-compatible MX27C4096. Both can have 40 pins. The sole automatic 40-pin
recipe matches the latter layout. In a bottom-aligned DIP-40:

| Role | Current probe ZIF pin | MX27C4096 package pin | MX27C4100 needs |
|---|---:|---:|---|
| 5 V operating supply | 44 | 40, VCC | Package21 / ZIF25 |
| 12 V signature input | 35 | 31, A9 | Package39 / ZIF43 |
| ID address A0 | 25 | 21, A0 | Package9 / ZIF13 |
| Data bit zero | 23 | 19, Q0 | Package13 / ZIF17 |

On an MX27C4100 the current signature route therefore targets BYTE/VPP rather
than A9. Do not retry alternative high-voltage pinouts blindly. Adding its
manual device operations did not add an automatic ROM-layout probe.

The native recipe and original table agree; this is a limitation of the
recovered automatic route, not evidence that the C table was mistranscribed.
The catalogue expects `00C2/B800`. The reported `0000/0061` is not that identity.
The manufacturer document also specifies that pair in its mode table.
[Macronix PM0197, pin diagrams and mode tables](https://www.wolfgangrobel.de/electronics/datasheets/eprom/MX27C4100.pdf).

### TC574200D: same unsupported route closure

The 13.10 catalogue assigns TC574200D the same `GAAB___.rez:D2c` definition
as MX27C4100, with manufacturer/device values `98/8F`. This is source evidence
for sharing its selected-device procedure, not independent datasheet proof of
the Toshiba's signature behavior. Its reported `00/00` cannot establish identity.
No guess at a replacement Toshiba signature sequence has been implemented.

### M27C160: expected B1, reported B0

The ST datasheet specifies manufacturer `20`, device `B1`, A9 at signature
voltage, VPP=VCC=5 V, A0 low/high, other address lines low, and Q15–Q8 zero.
Its low-byte capture order in the 42-pin recipe agrees with the package diagram.
The software's per-pin response decoder preserves every bit in synthetic replies,
including Q0. It has no evidence-based reason to change `B0` into `B1`.
[ST M27C160 Rev5, DIP connections and electronic signature](https://media.digikey.com/pdf/Data%20Sheets/ST%20Microelectronics%20PDFS/M27C160.pdf).

The false M29F002 candidate is now rejected for incompatible pin count. The
incorrect raw B0 acquisition remains unresolved: active FPGA context, actual
routing/control state, contacts and electrical sampling remain possible causes.
Neither an incorrect chip nor an original-software bug has been established.
The 42-pin recipe also tries BYTE/VPP low before high; source parity alone does
not establish that every attempted pattern satisfies this part's ID conditions.

## Missing FPGA precondition — unresolved, high priority

Windows Auto-ID handler `00491350` first calls common preflight `004251A0`.
That preflight resets outputs and conditionally loads its expected baseline
image through `0043D3F0`: `38 AA 55` followed by 2,778 bytes. These operations
are visible in the retained original listings, including the actual header at
`009F8AD8`. The default image pointer at `0076CAF8` resolves to `009DB5E8`,
whose 2,778-byte SHA-256 is the already verified `1605d610…08f0bab` idle image.
Pointer tracking avoids a redundant upload when its selected image
is already current.

The Linux GUI Auto-ID worker calls transport initialization, arms the owner and
runs the probe. Neither that worker nor the native Auto-ID owner loads or
verifies an idle image. USB transport initialization does not establish FPGA
configuration, and reset49 does not reconfigure the FPGA. Normal device owners
usually restore idle, but that is an inherited assumption, not a local guarantee.
This audit did **not** close this gap. It must not be reported as electrically
qualified or safe for arbitrary previously active configurations.

Next implementation should require the verified BYO idle image before USB work,
perform reset/load/probe on the same owned handle, and exercise upload failures
and independent cleanup. Use the existing contact/self-test upload machinery;
do not embed vendor bitstreams in the application or release. Then add explicit
pinout selection for incompatible same-pin-count EPROMs before any new 12 V
signature route is enabled. Manual selection remains necessary for parts without
a readable signature. It continues to determine device operations.

## Verification and limits

- Six native recipe structures compared field by field against the SHA-pinned
  original 13.10 image: control pins, capture order, width and retry pins agree.
- Twelve bounded original x86 executions cover the six recipes with immediate
  success and invalid-first sampling. The actual original branch/loop executes;
  I/O, clock, DAC conversion and electrical behavior are explicit hook boundaries.
  Every completed original ID pair is followed by reset. Requested voltages are
  5 V / 5 V / 12 V; calibration accuracy is not proved here.
- Forty-four native cases cover all recipes and retry counts, zero/FF/FFFF,
  shifted insertion without rail writes, failed intermediate reset with cleanup,
  all sixteen individual word bits, real `20/B0` rejection at42 pins and compatible
  `20/B1` candidates. These are digital transport fixtures, not chip simulations.
- Existing native Auto-ID owner/watchdog/failure tests and core tests pass.
  Production C, CLI and GTK build. No new hardware qualification is claimed.
- Invalid manufacturer results produce no automatic identity. Probe-only mode
  supplies a package constraint; it is not identification.

Reproducible source audit: `tools/audit_eprom_identity.py`. Native regression:
`c/tests/test_auto_id_audit.c`. Receipt:
[data/eprom_identity_audit_20261202.json](data/eprom_identity_audit_20261202.json).
The earlier GitHub investigation remains [here](GITHUB_CONTRIBUTOR_FINDINGS.md).
