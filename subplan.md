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

Latest tested commit: `b3e355f` (independent per-panel fresh GPU oracle).
Current microstep: actual GPU atomic witnesses for every mip level; RED showed
zero/missing level witnesses on both drivers, GREEN passes all levels and all
nine mutations per driver (`review-fixes/mip-witness-green.txt`). Same-value-only
mip suppression is independently killed; counters are read back from GPU work.
I1 corrected locally; final full-suite/target package gates remain pending.
Next: I2 saved-report failure tests and standalone-only backend diagnostic routing.
Blockers: none for local implementation; actual Switch execution is a later gate.
Final testable NRO: pending; do not hand off the prior package as review-corrected.
Evidence: `_build/evidence/anisotropic-filter-probe/review-fixes/`.
Deferred M1: host TIME_UTC spans descriptive only, excluded from performance acceptance.
