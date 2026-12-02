# Standalone anisotropic-filter probe — current subplan

Scope: one focused correction pass for accepted review findings I1/I2. Sole main
checkout; no game/production changes, dependencies, push or release. Hardware
support and integration remain unverified. Checkpoint: `3ac79d7`.

- [x] Read complete independent review and actual mutation evidence.
- [x] Preserve new baseline: 7,174 files / 6,040,580,072 bytes; original package,
  review evidence and generic outputs protected. Authorized ledger update has a
  separate before-copy in review-fixes; original report stays unchanged.
- [ ] I1 RED: each writer filtered panel versus fresh post-write decode oracle;
  independently suppress second mip generation on both ANGLE drivers.
- [ ] I1 GREEN: actual per-level GPU mip-work witnesses and panel assertions;
  small tested commits.
- [ ] I2 RED/GREEN: standalone-only bounded backend diagnostics into the real
  saved-report path; actual compiler/link/readback failures and truncation tests.
- [ ] Clean separate Switch build, reviewed package identity/hash/ELF/RomFS checks.
- [ ] Full configured host suite, old/new mutation gates and canonical parity;
  restore/check protection, update report and final artifact instructions.

Latest tested commit: `4759ecb` (I1 per-level GPU mip witnesses).
Current microstep: I2 standalone report module/wrapper and real saved-file tests
pass both ANGLE drivers (`review-fixes/diagnostics-green-verified.txt`, two tests).
RED reproduced actual compiler text only on stderr and absent from saved log.
GREEN saves compile/link details, real STORE error 0x0502, boundary-map error and
reserved truncation/footer within 12 KiB; process stderr handle is never reassigned.
Next: wire this tested sink into standalone main/Makefile, update README, clean build.
Blockers: none for local implementation; actual Switch execution is a later gate.
Final testable NRO: pending; do not hand off the prior package as review-corrected.
Evidence: `_build/evidence/anisotropic-filter-probe/review-fixes/`.
Deferred M1: host TIME_UTC spans descriptive only, excluded from performance acceptance.
