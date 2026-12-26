"""Passive 100 Mbit/s each way experiment. ngspice-44.2 via libngspice, NumPy.
Single DATA net, two simultaneous senders, separate reference clock and return.
Only a passive front end. No comparator macromodel or BER inference.
"""
import argparse
import ctypes as ct
from ctypes.util import find_library
from dataclasses import dataclass
from itertools import product
import numpy as np


class Vector(ct.Structure):
    _fields_ = [("name", ct.c_char_p), ("type", ct.c_int), ("flags", ct.c_short),
                ("real", ct.POINTER(ct.c_double)), ("complex", ct.c_void_p),
                ("length", ct.c_int)]


class Spice:
    """Synchronous calls only. Keep callback function pointers alive for the session."""
    def __init__(self):
        cstr, ptr, integer = ct.c_char_p, ct.c_void_p, ct.c_int
        self.lib = ct.CDLL(find_library("ngspice") or "libngspice.so.0")
        self.log, self.fatal = [], False

        @ct.CFUNCTYPE(integer, cstr, integer, ptr)
        def display(line, idx, _):
            self.log.append(line.decode(errors="replace"))
            return 0

        @ct.CFUNCTYPE(integer, integer, ct.c_bool, ct.c_bool, integer, ptr)
        def stopped(code, imm, quit_, idx, _):
            self.fatal = True
            return 0

        self.callbacks = (display, stopped)
        self.lib.ngGet_Vec_Info.argtypes = [cstr]
        self.lib.ngGet_Vec_Info.restype = ct.POINTER(Vector)
        self.lib.ngSpice_Init.argtypes = [ptr]*7
        self.lib.ngSpice_Circ.argtypes = [ct.POINTER(cstr)]
        self.lib.ngSpice_Command.argtypes = [cstr]
        self.check(self.lib.ngSpice_Init(display, None, stopped, None, None, None, None))
        self.check(self.lib.ngSpice_Command(b"set nomoremode"))

    def check(self, rc):
        if rc or self.fatal or any("error" in x.lower() or "aborted" in x.lower()
                                  for x in self.log):
            raise RuntimeError(self.log[-12:])

    def run(self, deck):
        self.log.clear()
        lines = deck.encode().splitlines()
        data = (ct.c_char_p * (len(lines)+1))(*lines, None)
        self.check(self.lib.ngSpice_Circ(data))
        self.check(self.lib.ngSpice_Command(b"run"))
        out = {}
        for name in ("time", "a", "b", "ra", "rb", "va#branch", "vb#branch"):
            v = self.lib.ngGet_Vec_Info(name.encode())
            if not v or v.contents.length <= 1 or not v.contents.real:
                raise ValueError((name, self.log[-5:]))
            out[name] = np.ctypeslib.as_array(v.contents.real,
                                             shape=(v.contents.length,)).copy()
        self.check(self.lib.ngSpice_Command(b"destroy all"))
        self.check(self.lib.ngSpice_Command(b"remcirc"))
        return out


def symbols(extra):
    # A cyclic order-3 de Bruijn word over all four simultaneous TX pairs.
    # Add its last two symbols as warmup, so the first scored bit has a full history.
    seq = []
    used = set()

    def visit(a, b):
        for c in range(4):
            if (a,b,c) not in used:
                used.add((a,b,c))
                visit(b,c)
                seq.append(c)

    visit(0, 0)
    code = seq[-2:] + seq
    if len({tuple(code[i:i+3]) for i in range(64)}) != 64:
        raise ValueError("incomplete pattern")
    random = np.random.default_rng(2612).integers(0,4,extra).tolist()
    pair = np.array(code + random, dtype=int)
    return pair & 1, pair >> 1


@dataclass(frozen=True)
class Link:
    series: float = 82
    cap_pf: float = 4
    skew_ns: float = 0
    td_ns: float = .35
    rise_ns: float = .8
    z0: float = 100
    corner: int = 0
    swing: float = 2.5


def source(tag, bits, skew, rise, volts):
    lines = [f"V{tag} d{tag} 0 PWL(0 {bits[0]*volts}"]
    for i in range(1, len(bits)):
        if bits[i] != bits[i-1]:
            t = i*10+skew
            lines.append(f"+ {t}n {bits[i-1]*volts} {t+rise}n {bits[i]*volts}")
    lines[-1] += ")"
    return lines


def deck(cfg, bits, dt_ps):
    lines = ["pinbus separate TX sources, matched series resistors, passive replicas"]
    for j, tag in enumerate("ab"):
        f = cfg.corner*(1-2*j)
        v = cfg.swing*(1+.05*f)
        lines.extend(source(tag, bits[j], j*cfg.skew_ns, cfg.rise_ns, v))
        # Sense the loaded transmitter pad, not an ideal digital value.
        lines += [f"Vrail{tag} v{tag} 0 {v}",
                  f"Rdriver{tag} d{tag} tx{tag} {18+6*f}",
                  f"Rseries{tag} tx{tag} {tag} {cfg.series*(1+.01*f)}",
                  f"Rlocal{tag} tx{tag} r{tag} {200*(1+.01*f)}",
                  f"Rupper{tag} v{tag} r{tag} {400*(1-.01*f)}",
                  f"Rlower{tag} r{tag} 0 {400*(1+.01*f)}",
                  f"Cin{tag} {tag} 0 {cfg.cap_pf}p",
                  f"Cref{tag} r{tag} 0 {cfg.cap_pf}p"]
    lines += [f"Tdata a 0 b 0 Z0={cfg.z0} TD={cfg.td_ns}n",
              ".options reltol=0.0001",
              ".save v(a) v(b) v(ra) v(rb) i(va) i(vb)",
              f".tran {dt_ps}p {10*len(bits[0])}n 0 {dt_ps}p", ".end"]
    return "\n".join(lines)


def evaluate(spice, cfg, bits, dt_ps=50):
    values = spice.run(deck(cfg, bits, dt_ps))
    t = values["time"]  # seconds, preserving the solver’s adaptive substeps
    n = len(bits[0])
    if (not all(np.isfinite(x).all() and len(x) == len(t) for x in values.values())
            or (np.diff(t) <= 0).any() or t[-1] < n*10e-9-1e-14):
        raise RuntimeError("invalid transient")
    # Sample at 8.75 ns, +/-0.5 ns aggregate uncertainty, 0..4.5 ns assumed delay.
    # Every simulated point in the aperture must have the correct sign + 50 mV.
    start = (10*np.arange(2,n) + 3.75)*1e-9
    end = start+5.5e-9
    results = []
    for tag, other in zip("ab", reversed(bits)):
        v = values[tag]-values["r"+tag]
        margin = []
        for i, (lo, hi) in enumerate(zip(start,end)):
            segment = v[np.searchsorted(t,lo):np.searchsorted(t,hi)]
            bounds = np.interp([lo,hi],t,v)
            sign = 2*other[i+2]-1
            margin.append(min((sign*segment).min(), (sign*bounds).min()))
        results.extend(margin)
    peak = max(abs(values[k]).max() for k in ("va#branch","vb#branch"))
    result = np.array(results)
    return len(result), int((result < .05).sum()), float(result.min()), float(peak)


def corners(swing, series):
    for p in product((3,7), (-.4,.4), (.2,.6), (.6,1.3), (90,110), (-1,1)):
        yield Link(series, *p, swing)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--deck", action="store_true", help="print nominal SPICE netlist only")
    p.add_argument("--sweep", action="store_true")
    p.add_argument("--low-drive", action="store_true", help="1.8 V TX, 120 ohm series")
    p.add_argument("--extra", type=int, default=0, help="additional pseudorandom pairs")
    p.add_argument("--step-ps", type=int, choices=(25,50), default=50)
    args = p.parse_args()
    if not 0 <= args.extra <= 8192:
        p.error("extra must be 0..8192")
    bits = symbols(args.extra)
    swing, series = (1.8, 120) if args.low_drive else (2.5, 82)
    nominal = Link(series, swing=swing)
    if args.deck:
        print(deck(nominal, bits, args.step_ps))
        return
    sp = Spice()
    for cfg in [Link(1000, 30, swing=swing), Link(1000, swing=swing), nominal]:
        print(cfg, "bits, aperture violations, minimum V, peak driver A",
              evaluate(sp,cfg,bits,args.step_ps), flush=True)
    if args.sweep:
        checks = [(evaluate(sp,c,bits,args.step_ps), c) for c in corners(swing, series)]
        worst, config = min(checks, key=lambda x:x[0][2])
        print("corners",len(checks),"bits",sum(x[0] for x,_ in checks),
              "violations",sum(x[1] for x,_ in checks),
              "peak source mA",max(x[3] for x,_ in checks)*1e3)
        print("worst",config,"raw mV",worst[2]*1000,"reserve mV",worst[2]*1000-50)
        if any(x[1] for x,_ in checks):
            raise SystemExit(1)


if __name__ == "__main__":
    main()
