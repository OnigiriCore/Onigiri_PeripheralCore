# Local verification

[Home](../README.md) · [Target matrix](../SUPPORT_MATRIX.md) · [Source contract](contracts/HAL_CONTRACT.md)

Run from the repository root. The host suite uses Python 3.10 or later and GCC or Clang with C11 support. The script stops on the first error. Local harness reports go to `harness/reports/` and failure records to `harness/failures/`. Build output stays under `build/` or in temporary directories.

```sh
python3 tools/check_host.py
```

The suite runs native and adapter tests, board validation, four representative migration trials, three source-port checks and the FOC/SPI host model. A blocked migration fixture is intentional. The validator fails if its classification changes.

For just the native and adapter tests, run `python3 tools/mcu.py smoke`. Check [the local command list](../AGENTS.md) to isolate a failure. On Windows set `CC` to a GCC-compatible compiler and use your installed Python launcher.

## Vendor checks

Run `python3 tools/mcu.py doctor` to see which local toolchain paths are set. Identify the exact device and pack in the [matrix](../SUPPORT_MATRIX.md). For example, set `XCDSC_ROOT` and `DSPIC33CK_MP_DFP_ROOT` for ck. Then run:

```sh
python3 tools/mcu.py gate ck
```

Replace ck with the listed target key. The gate reruns host checks and builds the selected target. A missing toolchain or a failed gate leaves the target unqualified. Do not reuse an older output as evidence. See [application validation](../examples/migration/actual/) for the separate application builds.

## Snapshot check

On a clean Git checkout, run `python3 tools/check_snapshot.py`. This checks the committed paths and bytes against [SOURCE.sha256](../SOURCE.sha256) and rejects tracked changes or new unignored files. For a source archive, use `sha256sum -c SOURCE.sha256` to verify listed files. Checksums establish reproducibility only. Review the contents and provenance of changes before updating the list.

## FOC and LAN9253

Run `python3 tools/mcu.py host` for the fixed-point numerical tests and the
SPI register/FIFO model. No external fieldbus stack is needed. A model pass
does not establish hardware timing, safe drive operation or conformance.

For an external EtherCAT stack use `mcu_hal_lan9253_pdi_open`, then
`mcu_hal_lan9253_pdi_read` and `mcu_hal_lan9253_pdi_write` with a single
serialized caller. Set up a monotonic time source and bounded mode-0 SPI
first. Use indirect SPI (0x80), ordinary reads and no dummy bytes.
Compile the driver with `MCU_HAL_LAN9253_BURST=1` only for a backend supporting
35-byte transfers under one software CS assertion. Keep the legacy demo's AL
state machine separate. Rebuild callers after updating the controller struct.
