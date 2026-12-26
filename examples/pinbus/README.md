# Pinbus experiments

[日本語](README.ja.md) · [Project home](../../README.md) · [Verification](../../docs/DEVELOPMENT.md)

Try motion compression, ADC phase correction and parallel serial reception with synthetic data. Each example is independent. These experiments use a separate test harness and do not change the supported HAL targets.

## Run the host tests

From the repository root on Linux, use Python 3.12, NumPy, GCC with the undefined-behavior sanitizer and IPv4 loopback. The standard HAL tests do not need these additional packages. The harness writes to build/pinbus/bench and never programs a board.

~~~sh
python3 -B examples/pinbus/bench/verify.py host
~~~

The last line should report that the host checks completed. An assertion, a nonzero exit code or a missing dependency means the run did not pass. Keep Python assertions enabled.

| Example | What to try | What the test checks |
|---|---|---|
| [Motion blocks](bench/motion.h) | Send the same 5 ms block twice | Recover all 640,000 integer positions at logical ticks. Reject bad block boundaries, invalid codes, missed deadlines and conflicting copies. |
| [ADC alignment](bench/filters.h) | Estimate all eight inputs at the first or last conversion in a scan | Compare C and NumPy results exactly for 16,208 Q16 outputs. Check phase with a 12-bit synthetic sine. |
| [Parallel UART](bench/lanes.h) | Process a 16-bit port snapshot at each tick | Check 16 independent 8N1 senders, identical or mixed baud rates, false starts and stop errors. |
| [Bit-serial arithmetic](bench/filters.c) | Feed the least significant bits first | Compare each result with integer arithmetic modulo the word size. Saturation and MSB-first inputs are outside this model. |
| [Parallel words and state tables](data.h) | Transpose lanes or generate a [state table](table.py) | Exercise all port patterns with two tables. The table contains output bits and next state only. |
| [Bus fanout](bench/fanout.h) | Supply callbacks for chip select, synchronous byte exchange and monotonic time | Test cleanup and deadline handling with a simulated SPI loopback. Validate counts and provisional IDs after platform I³C discovery. |

### Motion wire format

Use an array of 100 time steps × 32 axes in time-major order at 20 kHz. Each packet starts with OB09, a 32-bit sequence and a 64-bit sample index equal to 100 times the sequence. All integers are little-endian. Each 45-byte axis record holds two signed 32-bit anchors and 98 second differences offset by three, packed least significant bit first. Differences must be in [−3, 3]. The unused code 7 and nonzero padding are invalid. Ignore the output on any encoding or decoding error.

This requires preplanned trajectories. A second derivative bounded by 400 million counts/s² gives a second difference of at most one count before rounding. Nearest-integer rounding adds at most two counts. Two copies of the 1,456-byte payload cost an estimated 4.8704 Mbit/s with IPv4/UDP on untagged Ethernet, including preamble and gap. This excludes bus arbitration, synchronization and retries. The [loopback exercise](bench/exercise.py) does not drive actuators.

### Sampling constraints

- ADC inputs are 12-bit unsigned codes in channel order, spaced 1 µs apart. Zero-initialize scan_store. Discard the first 11 scans. Divide the signed accumulator outputs by 65,536 for ADC units. The [coefficient model](bench/phase.py) assumes 0–5 kHz signals. Aligning to the newest sample increases white-noise gain by up to 6.71 dB. Verify settling and timing before relying on any phase estimate.
- UART inputs idle high. Initialize a Receiver with prev equal to 0xffff and all other fields zero. Call sample with a port word and a byte consumer. LaneEvent reports framing errors, glitches and completed lanes as masks. At 921,600 snapshots/s the default is 115,200 baud. Define MIXED for repeating groups of 115,200, 57,600, 38,400 and 19,200 baud. The example uses GCC-compatible bit-count intrinsics. Buffering and real-time scheduling are platform responsibilities.
- The chip-select tests exercise a software count limit. They make no claim about physical pin availability. The PID checker expects a valid array containing the declared number of entries.

## Optional checks

~~~sh
python3 -B examples/pinbus/bench/verify.py rtl
python3 -B examples/pinbus/bench/verify.py analog
python3 -B examples/pinbus/bench/verify.py xc
~~~

- **rtl** uses Verilator 5.054, C++20 and Yosys 0.72 or yowasp-yosys. It checks a 256-symbol burst, 4,096 affine words, and 100,000 bits in each direction with deliberate errors. Generic synthesis gives no board-specific timing guarantee.
- **analog** uses libngspice 44.2 and NumPy. The [passive circuit model](duplex.py) sweeps 64 cases per drive option at a target of 100 Mbit/s per direction. It assumes separate drivers, a common return and an external reference clock. Do not connect push-pull outputs directly. The model omits comparator recovery, driver limits and measured jitter.
- **xc** links both UART configurations with the portable kernels for dsPIC33AK512MPS512. Set XCDSC_ROOT to the XC-DSC 4.00 directory containing bin and DSPIC33AK_MP_DFP_ROOT to the extracted MP DFP 1.6.273 root. The [link probe](bench/link_probe.c) contains no pin or register initialization. The all option runs host, rtl and analog. Run xc separately.

Physical HIL, continuous throughput, timing closure and bit error rates remain unverified.
