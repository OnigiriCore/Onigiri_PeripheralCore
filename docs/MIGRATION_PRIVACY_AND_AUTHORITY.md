# Migration privacy and authority

| Question | Evidence authority |
|---|---|
| Observed source/API migration gaps | Offline Migration Accelerator |
| Exact-device compile/link | Current vendor compiler/DFP receipts and artifact hashes |
| Physical function, timing, performance | Measured hardware evidence |
| Safety, security, production approval | Separate qualified review |

No state automatically promotes another. An API-name match cannot establish
performance equivalence. A surrogate board cannot close an exact-device HIL gate.

## Sharing boundaries

`customer-report` removes source contents, file paths, project names, and the
detailed inventory. It keeps technical device metadata, API identifiers,
requirements, and fingerprints. Inspect them before sharing: arbitrary source
identifiers are not a guaranteed anonymity boundary.

`assess --include-paths`, detailed technical reports, and `evidence-pack` can
contain detailed local evidence. They are not sanitized sharing packages.
The tool makes no network requests and never automatically uploads an artifact.

## Hardware evidence

`HIL=PASS` requires an explicitly supplied evidence file. Packaging a file
does not verify measurement completeness. Keep a physical review of the exact
device, board, firmware, wiring, instruments, test conditions, and results.

## Technical feedback

The local feedback database accepts only declared technical fields. Unknown or
identifying field names are rejected; values must also be non-identifying.
Summaries support reviewed rule proposals and never automatically alter rules.

The [Japanese guide](MIGRATION_ACCELERATOR.ja.md) describes these same boundaries.
