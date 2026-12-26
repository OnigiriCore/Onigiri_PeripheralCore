"""Ideal scan of eight sequential channels, one conversion each microsecond."""
import numpy as np

N = 12
SCALE = 65536


def design(age, lag, reg):
    # The newest sample is age us older than the last conversion in this scan.
    # Compare to a reference taken lag us before that last conversion.
    times = (age - lag + 8 * np.arange(N)) * 1e-6
    if lag == age:
        return np.eye(1, N, dtype=np.int64)[0] * SCALE
    grid = np.linspace(0, 5000, 501)
    e = np.exp(-2j * np.pi * grid[:, None] * times)
    r = (e.conj().T @ e).real / len(grid) + reg * np.eye(N)
    s = np.ones((N, 1))
    # Real FIR, penalise noise gain, exact DC constraint.
    v = np.linalg.solve(np.block([[r, s], [s.T, np.zeros((1, 1))]]),
                        np.r_[e.real.mean(0), 1.0])[:-1]
    q = np.rint(v * SCALE).astype(np.int64)
    q[0] += SCALE - q.sum()
    return q


def response(freq, taps, lag):
    freq = np.asarray(freq)
    samples = np.exp(-2j * np.pi * freq[:, None] * 8e-6 * np.arange(N))
    delay = np.exp(-2j * np.pi * freq[:, None] * 1e-6 * (np.arange(7,-1,-1) - lag))
    return (samples @ taps.T / SCALE) * delay


def test(lag, reg):
    taps = np.stack([design(age,lag,reg) for age in range(7,-1,-1)])
    assert (taps.sum(1) == SCALE).all()
    grid = np.linspace(0, 5000, 50001)
    r = response(grid, taps, lag)
    phase = np.angle(r, deg=True)
    pair = np.max(np.ptp(phase, axis=1))
    gain = np.max(abs(abs(r)-1))*100
    noise = 20*np.log10(np.max(np.linalg.norm(taps/SCALE, axis=1)))
    high = np.angle(response([20000], taps, lag), deg=True)
    # Verify DC, pairwise phase spread and amplitude only on the design band.
    assert np.allclose(r[0],1)
    assert pair < (0.06 if lag == 0 else 0.004)
    assert gain < (0.23 if lag == 0 else 0.004)
    # Full-scale signed 16-bit data fits a signed 64-bit dot product.
    assert abs(taps).sum(1).max() * 32768 < 2**63
    print(f'     lag {lag} us, reg {reg:g}, pair {pair:.7g} deg, gain error {gain:.7g}%, '
          f'white noise gain {noise:+.4f} dB, at 20kHz max individual phase error {abs(high).max():.3f} deg')
    return taps


if __name__ == '__main__':
    print('11   raw pair @ 5kHz =',360*5000*7e-6,'deg. Grid 0:0.1:5000 Hz.')
    for lag,reg in [(7,1e-8), (0,1e-6)]:
        coeff = test(lag,reg)
        if '--coefficients' in __import__('sys').argv:
            print('     rows in acquisition order, taps newest first, divisor',SCALE)
            print(coeff)


def header():
    parts = ['/* Q16 coefficients, in conversion order, newest tap first. */']
    for label, lag, reg in [('early', 7, 1e-8), ('late', 0, 1e-6)]:
        rows = [design(age,lag,reg) for age in range(7,-1,-1)]
        parts.append(f'static const int32_t {label}_q[8][12] = {{')
        parts += ['    {'+', '.join(map(str,row))+'},' for row in rows]
        parts.append('};')
    return '\n'.join(parts)+'\n'
