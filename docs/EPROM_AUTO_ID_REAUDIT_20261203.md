# EPROM Auto-ID re-audit — 2026-12-03

## Latest implementation — M27C160 lower-byte matching

Per the owner’s instruction, the shared C/GUI EPROM Auto-ID matcher now uses
Q7–Q0 for the ST/SGS-Thomson M27C160 DIP-42 identity. Lower bytes must be20/B1;
upper bytes are ignored for this device-specific matching rule, while both raw
words remain intact in results and GUI diagnostics. Thus0020/00B1,
2020/B1B1 and2020/00B1 identify the part. Reported2020/B1B0 still does not:
its lower device byte isB0. No high-byte fallback or ID correction is applied.
Existing exact-word aliases and M27C800’s separate rule remain intact. This
exception does not broaden other devices’ ID matching or override the package
and EPROM category gates.

The identification conditions are compatible across the documents: nominal5V
operation,12V A9 signature mode, A0 selecting manufacturer/device, and other
addresses low. **Programming algorithms must not be assumed identical:** the
SGS-Thomson1992 table9/flowchart specifies10µs pulses (printed191–192), versus
45–55µs/nominal50µs in later ST Rev5. The old and new programming voltage tables
use nominal6.25V VCC and12.5V VPP, with different VPP tolerances. This change
only identifies the part; it neither changes the selected programming workflow
nor qualifies that workflow for every historical silicon revision. Manual device
selection still determines operations. Revision-specific programming remains a
separate evidence requirement.

Guard1796326796356308855-eprom-auto-id-lower-byte passed the rebuilt desktop,
**62 native cases and seven actual GUI worker cases**, all offline. Tests cover
both documented ID forms, mixed/irrelevant upper bytes per the requested policy,
raw preservation, incorrect lower bytes, cross-package rejection and unchanged
generic ranking. No hardware commands or GitHub/publication changes were made.

The sections below retain the original audit and subsequent source discoveries;
the implementation status here supersedes earlier statements that M27C160 had
no matching exception.


## Result

The new [issue8 comment](https://github.com/ashurbanipal-labs/lt48uxp/issues/8#issuecomment-7387594984)
revealed a real gap in the previous audit: **M27C800 is allowed to drive the
same signature byte on both halves of its 16-bit bus**. The acquisition decoder
preserved those bits correctly, but catalogue matching rejected the valid word
pair `2020/B2B2` against the byte-valued `20/B2` catalogue entry. The previous
report incorrectly treated this M27C800 response as unexplained duplication.

This is corrected locally in C and the existing GUI identification worker.
No physical retest, release, upload or GitHub issue change was performed.

## Device-specific findings

| Report | Evidence and result |
|---|---|
| M27C800 `2020/B2B2` | ST's January 2000 datasheet, Table4, explicitly pairs Q15/Q7 through Q8/Q0. This is a valid signature. A narrowly scoped authored matching rule accepts this complete pair for the ST M27C800 DIP-42 catalogue entry. |
| M27C160 `2020/B1B0` | Later ST Rev5 specifies `0020/00B1`, but the SGS-Thomson1992 databook documents20/B1 on either bus half. Thus nonzero upper bytes are not universally invalid across revisions. The low-byte B0 still differs from documented B1; no masking, high-byte selection or B0-to-B1 correction is applied. |
| D27C4000 `10/08` | Working identification: NEC uPD27C4000. The complete NEC datasheet scan documents no electronic-signature mode or ID codes. Lloyd Research’s programmer manual explicitly lists internal identification as No. Treat as not automatically identifiable; reported `10/08` is not a validated signature. |
| Different 40-pin choices return identical results for a 42-pin chip | Expected: the socket probe determines the package span. The JEDEC/ROM choice resolves an ambiguity only when that span is40 pins; it does not force a42-pin chip into a40-pin recipe. |

Sources:

- [ST M27C800 January2000 datasheet, Table4, page3](https://dforce3000.de/pub/datasheets/27c800.pdf).
  Its revision history records an electronic-signature table change on25Jan2000.
- [ST M27C160 Rev5, section2.9/Table3, page11](https://media.digikey.com/pdf/Data%20Sheets/ST%20Microelectronics%20PDFS/M27C160.pdf).
- [Intel 27C400 preliminary datasheet](https://datasheet.octopart.com/D27C400-150V10-Intel-datasheet-180112292.pdf),
  Figure2 identifies the ceramic package as D27C400 and gives its40-pin ROM layout.

The contributor now reports matching results using an unmodified bridge on
LT48XP and a separate AR48/LPT path, with original Windows/DOS comparisons.
This weakens the earlier bridge-specific hypothesis. Those are reported tests;
they have not been independently reproduced here. They are not grounds for
attributing the remaining M27C160 discrepancy to the bridge or to a hardware fault.

## Audit boundaries and original workflow

1. Existing closed evidence is reused: six original/native recipe tables;
   source preflight idle image; GPIO capture order; FX2 command09 instruction
   execution; native bit packing; watchdog, cleanup, insertion and pin-count gates.
   Those tests establish digital processing, not the contents of a real chip's
   signature outputs. The missing datasheet semantics were outside that proof.
2. A new audit follows original13.10 ID values beyond acquisition:
   `00491350 → 0047F7C0 → 0047FD00`, storage at dialog offsets680/682,
   then `004813BF → 004224C0 → 00421EC0` catalogue comparison.
   The original stores and compares16-bit words. Five bounded executions of the
   actual `00421EC0` comparison loop confirm exact word/category comparison;
   record lookup/list append are explicit hooks and catalogue arrays are fixtures.
   This does not independently reproduce the contributor's older Windows/DOS
   route or establish how their hardware samples the upper byte.
3. Thus there is no justification for a global low-byte mask. The new exception
   is an authored datasheet-backed correction to catalogue matching, rather than
   a claim that original13.10 normalizes mirrored bytes. Raw acquisition words,
   displayed diagnostics, signature voltages and hardware commands are unchanged.
4. The exception requires the complete `2020/B2B2` pair, measured42-pin package,
   ST manufacturer, exact M27C800 name, class2004/category0, stored20/B2 identity,
   plus the existing resolved42-pin carrier gate. It does not apply to M27V800,
   M27C160, arbitrary repeated bytes, generic manual ranking or other packages.
   Existing exact-word matches are retained for older/nonmirrored responses.

Authored rule:
`NewDeviceLib/sources/eprom-auto-id/signature_rules.h`.
Shared C integration: `lt48_installation_rank_auto_id_eprom_execution` through
its internal ranking loop in `c/src/installation.c`. The normal GTK worker
already uses this path; no separate GUI workaround or identity rewriting exists.
Manual device selection continues to determine operations.

## Verification

Guarded serial run:
`analysis/simulation-runs/1796325423110803404-eprom-auto-id-datasheet-audit`.
All four stages passed, with the existing1GiB aggregate limit:

- Build native identity regression, actual GTK worker fixture and desktop GUI.
- **53 native cases**: existing44 identity cases plus9 checks for documented
  mirrored matching, wrong/mixed word rejection, package constraints, raw-word
  preservation and unchanged generic ranking. `2020/B1B0` stays unmatched.
- **Five actual GUI worker cases**, including `2020/B2B2 → M27C800` while
  retaining raw words, existing explicit40-pin profiles, required idle resource
  before USB open, and layout-change invalidation. Transport is mocked; no USB.
- **Five actual original x86 catalogue comparison cases**. Source executable SHA
  is pinned; synthetic table input and hook boundaries are explicit in the receipt.

No programmer was opened and no voltage, program, erase or device-memory read
was performed. The desktop shortcut uses the rebuilt local GUI; restart it.
The toolbar work and user's unrelated PCB PDF were preserved.

## Remaining evidence

M27C160 still needs a capture that distinguishes actual chip outputs from the
sampled results: complete capture selectors/replies, A0 levels, BYTE/VPP level,
and the Q0/Q8 relationship around the two samples. LPT signal traces offered
by the contributor would be useful. No parts are available locally; repeating
packing-only simulations cannot establish those physical levels.

## NEC uPD27C4000 datasheet follow-up

Located the original NEC16-page datasheet scan (archive wrapper adds page17),
inspected every page visually. Saved privately as
`Components/NEC_uPD27C4000_datasheet.pdf`.
[Archive source](https://www.datasheetarchive.com/datasheet/UPD27C4000DZ-15/NEC?term=upd27c4000&version=1).

- Pages4–5 list/read out all seven operating modes: word read, byte read, output
  disable, standby, program, program verify and program inhibit. There is no
  electronic-signature mode, identification sequence, manufacturer ID or device ID.
- Page7 permits A9 up to13.5V as an absolute maximum. This alone does not
  document an ID mode or authorize treating a returned word as an identity.
- The [Lloyd Research L9000/M9000 programmer manual](https://www.jammarcade.net/files/Equipment/Manuals/LloydResearch/l9000man.pdf),
  section15.2 programming parameters, page77, explicitly lists NEC27C4000
  with **Int. Ident. = No**, corroborating the operational conclusion.

Conclusion: no documented usable Auto-ID for this part. Select NEC uPD27C4000
manually; do not add10/08 as its signature. An undocumented test mode is not
excluded by the absence of public documentation, but is not a support basis.
No code, voltage recipe or hardware operation was changed by this follow-up.

## Historical M27C160 revision finding

Manufacturer search found SGS-Thomson’s1992 Memory Products databook, printed
pages187 and193 (PDF188 and194). Table4 pairs Q7/Q15 through Q0/Q8 and specifies
20/B1; the description explicitly permits reading the identifier bytes from
either Q0–Q7 or Q8–Q15. This conflicts with the later Rev5 upper-byte-zero note.
The1992 table and description were visually checked against the scan. Hence the
previous universal claim that M27C160 upper bytes must be zero was too broad.
Mirrored2020/B1B1 has historical documentary support; reported2020/B1B0 still
contains an unexplained low-byte Q0 difference. No production matching exception
was added for M27C160 during this manufacturer search.

[SGS-Thomson1992 Memory Products databook](https://bitsavers.trailing-edge.com/components/sgs/_dataBooks/1992_SGS-THOMSON_Memory_Products_2nd_Ed.pdf).
Local copy: `analysis/eprom-auto-id-20261203/1992_SGS_Memory.pdf`.
