# Issue8: EPROM signature software trace — 2026-12-02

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

## Historical result — 2026-12-02 (M27C800 corrected above)

[Issue8](https://github.com/ashurbanipal-labs/lt48uxp/issues/8) reports
M27C160 `2020/B1B0`, M27C800 `2020/B2B2`, and a part named M27C4000 giving
`10/08` with the ROM choice, or `0000/0000` with JEDEC.
These reports are **not resolved**. This investigation finds no byte-duplication
in the traced C decoder or verified original FX2 handler. It does not establish
which component of the reporter's system produces the unexpected sampled bits.
There is no production fix, ID normalization, release or GitHub message in this
follow-up, and issue8 remains open.

## Exact path

1. `auto_id_read_pin_bits` constructs a512-byte USB request. Its first bytes
   are `09 10`: command09, followed by16 samples. The next16 bytes are selector
   codes, not values read from the EPROM.
2. For the42-pin layout, Q0–Q15 use this exact table, equal to the original
   Windows table at descriptor007E0084:

   ```text
   code: 40 48 50 58 64 6C 74 7C 44 4C 54 5C 68 70 78 80 (hex)
   ZIF:  17 19 21 23 26 28 30 32 18 20 22 24 27 29 31 33 (decimal)
   ```

3. Verified13.10 FX2 command09 dispatches to071C. AUTOPTR1 starts atF001,
   reads the count once, then advances to each selector. The real instructions
   OR the selector with02 and pass the full byte to031E in R7. Bit1 releases
   the selected GPIO output; bits2–7 retain the channel selection.
4. Helper031E drives that byte on Port B and performs an address-write
   handshake using the open-drain control direction bits. Helper02AC then
   releases Port B and reads it twice until stable. The handler masks the
   returned byte with01 and stores one result byte through AUTOPTR2 atFC02
   onwards. It does not copy an earlier group of eight results into the next.
5. The normal response prefix occupies bytes0–1. C consumes bytes2–17,
   placing result byte2+i at bit i of a16-bit accumulator. The original Windows
   function00496C50 consumes the same bytes and packs each consecutive group
   of eight into low then high bytes. Both preserve `2020`, `B1B0`, `B2B2`
   exactly if those bits were returned by the bridge.
6. Catalogue matching uses the sampled words. Its zero compatible candidates
   result is expected for those complete reported words; formatting is not
   turning an otherwise correct8-bit response into a duplicated word.

Capturing16 bits is intentional for the generic word-layout detector. For
M27C160 specifically, ST specifies the ID on Q7–Q0 and zeros on Q15–Q8:
[ST M27C160 Rev5, electronic signature](https://media.digikey.com/pdf/Data%20Sheets/ST%20Microelectronics%20PDFS/M27C160.pdf).
Changing the display to two digits would hide evidence. Keeping only the low
byte would still leave M27C160 reportingB0; choosing the high byte because it
matches a catalogue entry would not establish a correct acquisition.

## What the reported bits mean under this layout

| Word | Unexpected bits relative to the stated part's signature |
|---|---|
| Manufacturer2020 instead of0020 | Q13, sampled through ZIF29, is also reported high |
| M27C160 B1B0 instead of00B1 | Q0/ZIF17 is missing; Q8/ZIF18, Q12/ZIF27, Q13/ZIF29 and Q15/ZIF33 are also reported high |
| M27C800 B2B2 | **Corrected3Dec:** this is valid per ST Table4; the original interpretation of its upper bits was wrong. |

The M27C160 row is a diagnostic interpretation of the reported words, not
measurements of those physical pins. The former M27C800 fault interpretation
was incorrect; its documented mirrored signature is now accepted. Duplication alone does not establish a short, a single
stuck selector bit, a bad chip, or a particular firmware defect.

The literal name M27C4000 is absent from the13.10 catalogue inspected here.
The report does not establish that it means M27C4002 or another similar name;
no substitute part or electrical pinout has been assumed. Its exact marking
and package need clarification before judging which40-pin route applies.

## New offline execution evidence

Final serial1GiB guarded run:
`analysis/simulation-runs/1796231083555906136-eprom-issue8-source-bound-final`.

- 92 cases execute the unmodified verified FX2 command09 instructions,
  including031E and02AC, with declared ready/ACK and external Port B inputs.
  They cover the four C-transcript pin orders, signature words, zero/all-one
  words and every individual data bit. Actual production C capture/decoding
  runs in the same tests. Requests, selector order and decoded words agree.
- 23 cases execute original Windows function00496C50 from the SHA-pinned
 13.10 executable. Transport, readiness and memcpy are explicit hooks; actual
  request construction and reply packing run. Walking bits and the three
  reported words are preserved, with the same request as C.
- The C diagnostic helper described below builds with strict warnings and its
  help command runs. It has not been used on hardware in this investigation.

Firmware SHA256:
`1eb9585e4aa5f1b80bf50f7a821e3e665b2609783389d3026f36781702209a77`.
Windows executable SHA256:
`f2d49c20757eb99748e91a497f5849e26bf14167726f77a9f313a79244701c12`.

This closes the earlier unexecuted-FX2 test boundary for the verified image.
It does not prove a CPLD's physical logic, real timing/settling, or behavior of
an image with different bytes. Earlier failed development runs are retained;
they are not passing evidence. The abandoned counterfactual selector-bit fault
fixture referenced an unbound non-data pin and was not used to diagnose hardware.

## Remaining boundary and next concrete evidence

The issue8 reporter is also the contributor who described a patched FX2-to-LPT
bridge on an olderAR48 in [issue3](https://github.com/ashurbanipal-labs/lt48uxp/issues/3).
They reported manually bypassing the recognized-image flag. The earlier image
was5322 bytes with SHA256
`116e8163a45101e303ef4854b5f368450ae970d8ecdec7f54dc2775a3776ba2a`,
whereas the verified13.10 image is5319 bytes. The exact image running during
issue8 is not established, and those modified bytes are unavailable locally.
These facts make its firmware and wire behavior an unverified boundary;
they do not prove that the patch caused the symptom.

The next evidence is the actual running bridge image and the complete09 request
and raw reply for each signature sample. A native diagnostic helper is ready:
`tools/native_eprom_auto_id_trace.c`. It uses the existing production Auto-ID
owner and records requested ZIF selectors plus unmodified reply bytes, without
logging vendor FPGA/firmware payloads. Its built path is
`analysis/eprom-issue8-20261202/native-eprom-auto-id-trace`.

```text
native-eprom-auto-id-trace INSTALLATION BUS ADDRESS auto --execute
```

For an intentionally selected40-pin route, use `jedec40` or `rom40` in place
of `auto`, only after checking the actual part's pinout. This is a real
signature-voltage operation when executed; this investigation did not execute
it against any programmer. It performs no memory programming or erase, and
retains normal BYO validation, bounded transfers and independent cleanup.

A correct request with bad raw reply puts the discrepancy before the C decoder.
A raw reply that decodes differently from the GUI instead calls for checking
the actual installed library/build and decoding. The firmware/physical boundary
cannot be narrowed further from the three displayed words alone.

Receipt: [data/eprom_issue8_trace_20261202.json](data/eprom_issue8_trace_20261202.json).
