# Exit diagnostic batching — hardware comparison

This is a diagnostic-I/O-only test, not a stable-60-FPS fix or release. Replace **only the NRO** in your existing installation. Preserve `DATA/`, `DISC/`, `SAVE/`, settings and old packages. This folder contains no game data or settings.

Use the same settings as the deferred-diagnostics candidate, with `LOG: DEBUG` in your existing adjacent `settings.yaml`. Keep graphics, track, car settings, output/dock mode and route unchanged. Do not change game-update cadence to compare display submissions.

## One comparison

1. Keep the previous deferred candidate available (SHA256 `b33b9070a6173ead4df13cc3806260d1472264b630d6accb3a59428b5bcb925f`). Run two matched 2–3-minute solo races per candidate on the same circuit. Avoid Start/pause/disconnect in this main comparison.
2. Confirm startup black screen and periodic in-race stutter remain absent. Note any new audio/gameplay issue separately from uneven display cadence.
3. End normally and wait for results and the full export. Record explosion/end-to-first-visible-results with video if possible; the log's `RESULTS.TIM` open is not proof of visible results.
4. Send the **complete new dated log**, candidate checksum, dock/output mode, route and observations. Check ordinary platform/GPU `dropped=0`; tails and API-event overflow remain separate.
5. In separate safety runs, try a second race, pause/resume, then the normal exit chord. Keep the existing stock latch after MoveImage; this build does not rearm GPU ownership after pause. Also check `LOG: false` causes no new dated log.

## What changed and how to read the measurements

Structured in-race snapshots, timestamps, resets, capacity, reserved tails and overflow behavior are unchanged. After race display and GPU ownership have ended, existing text is emitted in a fixed **16 KiB** logger scope instead of flushing each line. The scope always drains before returning; final shutdown uses the same ownership gate. ERROR/FATAL still drain prior text and flush immediately before the existing fsync. Nested scopes are refused. Oversized lines use the original immediate writer without truncation. A write/flush failure disables the file logger, without an in-race retry loop.

All previous profile/API lines remain in order with original sample timestamps. Outer timestamps still describe export, not gameplay. The new `Deferred diagnostic batch export-us=... capacity-bytes=16384` marker measures both exporters **including their shared final flush**; its own write is outside the timer. Use this combined marker for observer cost. Legacy individual `export-us` markers remain, but exclude the final shared drain and may include flushing text buffered by the preceding exporter; do not sum them as completed export I/O. Catch-up fields/audio are not skipped or rebased.

Host tests reduced explicit flushes from 2,000 to 6 for an exact 2,000-line fixture. This is not a count of SD writes, a Switch timing benchmark or a promise of shorter hardware pauses. STORE remains synchronous with fresh complete guest RAM output; no renderer, GL query/drain, physics, audio or cadence change is included. Hard termination can still lose RAM diagnostics or the pending bounded batch. Hardware improvement is unverified.
