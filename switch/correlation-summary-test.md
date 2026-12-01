# Bounded race-exit diagnostic export test

This candidate corrects the oversized correlation log exported at race end.
**It is not an FPS fix.** Gameplay, graphics settings, exact flare reads, field
service, startup cache and the existing profile summaries are unchanged.

## Install and check (two solo races)

1. Back up your working `DemolitionRacer.nro`. Replace **only the NRO** with the
   file beside this guide. Do not replace `DATA`, `DISC`, `SAVE` or `settings.yaml`.
2. Leave your existing `LOG: DEBUG` and graphics settings unchanged. Logging off
   still creates no log file. No extra trace, marker file or setup is needed.
3. Use the same track, car, route and handheld/docked mode as the previous smooth
   baseline and latest test. Finish or leave the race through the same route.
   Note whether the race-end/results transition still stutters.
4. Start a second solo race in the same launch, repeat the route and exit
   normally. Check startup and the second race as well as the first race exit.
5. Send the new dated `DemolitionRacer_*.log` and tell us the route/output mode
   and what happened at both exits. Do not force-close during log export.

Host checks and the Switch cross-build do not establish on-device latency or
visible frame pacing. The hardware check remains open. There is no fixed
race-exit time guarantee for different SD cards or workloads. Asset-open times
in logs are not the first visible results frame.

## What the log now contains

The same numeric RAM recorder retains the initial 16-second / 8,192-slot window
and one separately reserved four-second / 2,048-slot recurrence after 32 quiet
updates. These are not GO, lap or section markers. No live text or file writes
are added. After GPU ownership and display exit, the existing 16 KiB logger
batch exports **version 2 compact correlation statistics**, at most **23 lines
and 8,192 bytes per scope**, rather than one text line per event. Original
platform/backend snapshots, startup/coverage payloads and reserved close tails
remain; the combined timer still includes final drain/flush, excluding its own
marker write. Immediate errors retain their existing handling.

The header says `summarized-records`, not raw records exported. `dropped` counts
capture overflow, not the deliberate omission of raw text. Capture time measures
only recorder-body CPU elapsed time, excluding caller clocks/argument reads and
copy-plan scans. Neither capture nor export CPU time is GPU busy time.

Each window reports retained kind counts, original application timestamp range
(minimum/maximum, because spans append on return), first/last update and origin,
STORE bytes and duration sum/min/max, duration bucket counts (`<1000`,
`1000..3999`, `4000..7999`, `8000..15999`, `>=16000` microseconds), projection
disabled/zero-point/depth rejection, positive depth and constructed COPY counts,
nonzero flags, flag OR/AND and counts for each flag bit 0..31. Screen x/y reject
reasons are **not inferred**: the numeric record does not retain the configured
screen bounds. Constructed COPY count is not GPU completion or visible flare.

Brightness is reduced only for STORE-used flare results; conditional-OT counts
are separate. Poll data includes actual serviced fields, positive/multifield
polls, maximum fields/poll, first/last original poll timestamps and field counts,
service/present duration totals/maxima, and coalesced zero-poll count/elapsed
coverage. Scanout counts distinguish physical y8/y264 and rejected presents.
All durations are nested CPU scopes; do not add them as a frame budget.

`store-previous-update-copy-observed` is a limited retained-order check, not a
pixel/order oracle. `predecessor-unobserved` and `copy-submits-unmatched` can
include legitimate carries across either window edge; overflow/incomplete
updates can also break the match. They are **not proof of lost reads or drops**.
Window summaries do not assert lifetime totals outside captured intervals.

**Tradeoff:** future logs no longer support fine-grained raw-event reconstruction
of projection/COPY/STORE/poll chains. The complete detailed latest hardware log
and its parsed persona11 evidence remain preserved locally. There is no raw
sidecar, archive worker or shutdown-only raw exporter. Hard termination can
still lose RAM diagnostics. Logging disabled does not capture/export them.
