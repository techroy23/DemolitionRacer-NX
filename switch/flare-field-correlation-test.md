# Flare and field-poll correlation diagnostic

This is an attribution build, **not an FPS fix**. It keeps the current gameplay,
renderer settings, exact flare readback, startup cache and deferred log batch.

## Switch test (two solo races)

1. Back up your working `DemolitionRacer.nro`. Replace **only that NRO** with the
   file beside this guide. Leave `DATA`, `DISC`, `SAVE` and `settings.yaml` alone.
2. Keep your existing `LOG: DEBUG` setting and all graphics settings unchanged.
   If logging is disabled, this build still creates no log file.
3. Launch normally. Use the same track, car, route and handheld/docked mode as
   your previous test. Do not pause or disconnect the controller during this run.
4. Pay attention to the first **16 seconds of the solo race loop** and the usual
   slow section after the finish line. Continue far enough to repeat that section.
   The capture clock is not a GO, lap or section marker.
5. Finish/exit normally, then start a second solo race in the same launch. Repeat
   the same route and exit normally again. Do not force-close while exporting.
6. Send the new dated `DemolitionRacer_*.log` from this launch. Tell us the track,
   output mode, whether both races slowed in the same place, and whether the
   explosion/results transition stayed smooth. A short video helps locate the
   section; the probe deliberately does not guess a lap/section identifier.

The existing low-frequency summaries remain. Additional numeric records stay in
RAM during play and are exported through the existing 16 KiB text batch after
race ownership/display exit. Hard termination can lose RAM records. The larger
exit log has not been timed on Switch; report any new results-transition pause.
Do not interpret CPU readback or swap wall time as GPU busy time.

## Capture scope and interpretation

Two finite windows per real GPU solo scope: the first 16 seconds from its first
main-loop update (8,192-record budget), then one four-second recurrence after
at least 32 updates whose opposite-bank flag predicts no STORE (separate
2,048-record budget). No overwrite or automatic repeated rearm. Exhaustion
increments `dropped`; missing events invalidate fine-grained attribution.
Outside these windows there is only constant-size trigger bookkeeping, not a
perpetual frame stream. Fresh scopes reset records, flags, counters and budgets.

`application-us` is the original application clock, not the outer export time.
`index` is append order: a span is appended on return with its original start
sample, so nested spans need not be in start-time order. `update` starts at one.
Packed positions/sizes have x/width in the low halfword and y/height in the high
halfword. Signed projection x/y/depth/flags retain their original bit patterns.

| kind | six numeric values, in order |
|---|---|
| 0 update | bank, guest field base `0x80065198`, flag 0, flag 1, track, burst 1/2 |
| 1 projection stage 0 | 0, bank, track, disabled flag, zero-point predicate, 0 |
| 1 projection stage 1 | 1, packed screen, depth, GTE flags, bank, track |
| 2 copy construction | bank, packed source, packed size, destination `(624,0)`, packet address, OT slot |
| 3 ordered copy submit | OT head, lowered job index, source x, source y, packed destination, packed size |
| 4 exact GPU STORE | elapsed us through publication, full byte count, packed source, packed size, 0, 0 |
| 5 track / 6 final submit | original CPU span duration us, then five zeros |
| 7 borrowed scanout | conversion/wrapper us, presenter us, packed physical origin, packed size, presenter result, submitted-OT sequence |
| 8 field poll | pre-service elapsed us, actual serviced fields, service us, present/wrapper us, resulting field count, 0 |
| 9 flare result | bank, brightness, conditional-OT predicate, STORE-used predicate, flag 0, flag 1; skipped STORE emits bank and zeros |
| 10 zero-field polls | count, sum of original elapsed us, then four zeros |

Zero-field polls are coalesced between serviced polls/update boundaries; no
extra clock is sampled for each empty poll. Positive polls retain the original
sample and separate existing service/present work. The scanout OT sequence is
**not a content-generation/cache-validity token**: other writes can change a page.
Copy-construction time is not execution time; kind 3 records actual validated
OT lowering/submission order. No new GL wait, query, VSync or poll is added.

The header reports fixed storage, event drops, inactive updates and measured
recorder-body CPU time. That time excludes caller argument/clock and copy-plan
scan overhead, and is quantized to application microseconds. It is not total
observer overhead or GPU time. Use matched hardware cadence/exit measurements
before concluding that the observer is negligible. Section/lap labels, GPU
queries and asynchronous guest publication are intentionally absent.

## Host qualification

`tests/test_race_correlation.py` executes bounded/reset/disabled/overflow logic
and the actual generated field-poll function. `tests/test_flare_projection.py`
compares complete guest memory/call counts against c249b899 with controlled GTE
inputs. `tests/run_flare_field_replay.py` extracts the actual flare builders and
consumer and uses the original generated OT/STORE/borrow/handoff hooks.

The synthetic changing-mask replay checks both origins 8/264, all 512 STORE
bytes, brightness/conditional draws, full canonical VRAM and nonzero perspective
sidecar/scanout equality with diagnostics off/on. It alternates queue-to-STORE
and identical-prefix completion before STORE, including the earlier wait in
completed CPU totals; an idle seeded gather is a separate floor. Completion
controls and byte-dump helpers exist **only in the isolated host fixture**.
Existing hazard/sidecar/private replay gates cover additional transfers/misses;
this small synthetic case is not a capture of the real slow section. Host ANGLE
results do not establish Switch latency, visible cadence or release readiness.
