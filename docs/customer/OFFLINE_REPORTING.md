# Standalone offline migration reporting

Run with Python 3.10 or newer, from the repository root, on Linux or Windows.
Use `python` instead of `python3` when appropriate for the Windows installation.

```bash
python3 tools/migration_accelerator.py customer-report PROJECT --out REPORT_DIR
```

Open `REPORT_DIR/customer-readiness.html` locally. The report has inline styling
and no network dependencies. Its JSON, Markdown, and ZIP counterparts describe
observed source/API classifications, static target gaps, and validation actions.

The report removes file paths, source contents, the original project name, and
detailed inventory. It retains technical metadata, API identifiers, requirements,
and fingerprints. Review the report before sharing; the tool cannot guarantee
that arbitrary identifiers in a project are anonymous.

## Build a standalone tool ZIP

```bash
python3 tools/migration_accelerator.py bundle-customer-tool --output onigiri-migration-tool.zip
```

The ZIP contains the stdlib-only CLI, technical rules and schemas, instructions,
`LICENSE`, `NOTICE`, and a closed `SHA256SUMS`. It contains no assessed project
source, downloaded vendor packages, telemetry, or automatic upload mechanism.
Unzip it and run the same `customer-report` command from its root directory.

The report supports engineering evaluation. Physical behavior, performance,
safety, security, price, availability, and production approval require separate
evidence. See the [English guide](../MIGRATION_ACCELERATOR.md) or
[日本語ガイド](../MIGRATION_ACCELERATOR.ja.md).
