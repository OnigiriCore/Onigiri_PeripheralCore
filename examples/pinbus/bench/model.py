"""Synthetic checks for item 9. Python 3.12 + NumPy. No hardware I/O."""
import struct
import numpy as np

RATE, AXES, BLOCK = 20000, 32, 100
HEADER = struct.Struct('<4sIQ')
SIZE = HEADER.size + AXES * (8+37)


def encode(seq, a):
    """32 int32 streams in columns. Two anchors then 98 second differences per axis."""
    if a.shape != (BLOCK, AXES) or a.dtype != np.int32:
        raise ValueError('expected 100 x 32 int32')
    y = a.astype(np.int64)
    d = np.diff(y, n=2, axis=0)
    if abs(d).max() > 3:
        raise ValueError('acceleration bound exceeded')
    wire = bytearray(HEADER.pack(b'OB09', seq, seq * BLOCK))
    for ch in range(AXES):
        wire.extend(struct.pack('<ii', *y[:2,ch]))
        packed = sum((int(res)+3) << (3*j) for j,res in enumerate(d[:,ch]))
        wire.extend(packed.to_bytes(37,'little'))
    assert len(wire) == SIZE
    return bytes(wire)


def decode(seq, wire):
    if len(wire) != SIZE or HEADER.unpack_from(wire) != (b'OB09',seq,seq*BLOCK):
        raise ValueError('length/sequence mismatch')
    result = np.empty((BLOCK,AXES), dtype=np.int32)
    for ch in range(AXES):
        off = 16+45*ch
        a,b = struct.unpack_from('<ii',wire,off)
        result[:2,ch] = a,b
        bits = int.from_bytes(wire[off+8:off+45],'little')
        for j in range(2,BLOCK):
            res = (bits & 7) - 3
            bits >>= 3
            c = 2*b - a + res
            if res > 3 or not -(2**31) <= c < 2**31:
                raise ValueError('invalid second difference or overflow')
            result[j,ch] = c
            a,b = b,c
        if bits:
            raise ValueError('nonzero padding')
    return result


def trajectory():
    t = np.arange(RATE)[:,None]/RATE
    phase = np.arange(AXES)[None,:]*(2*np.pi/AXES)
    hz = np.linspace(1,12,AXES)[None,:]
    # In counts/s^2: 43000*(2*pi*12)^2 + 4000*(2*pi*28)^2 < RATE^2
    real = (43000*np.sin(2*np.pi*t*hz + phase)
            + 4000*np.cos(2*np.pi*t*(hz+16) - phase))
    target = np.rint(real).astype(np.int32)
    return target

def network():
    target=trajectory()
    d = np.diff(target.astype(np.int64), n=2, axis=0)
    print('09   second difference range', d.min(), d.max())
    assert abs(d).max() <= 3
    decoded = []
    for seq, block in enumerate(target.reshape(-1,BLOCK,AXES)):
        packet = encode(seq,block)
        # Exactly one packet of each pair is erased. No arrival times modelled.
        copies = [packet,packet]
        copies[seq%2] = None
        valid = next(x for x in copies if x is not None)
        decoded.append(decode(seq,valid))
    restored = np.vstack(decoded)
    np.testing.assert_array_equal(target,restored)
    print('     exact values',target.size,'payload bytes',SIZE,
          'raw Mbit/s',target.nbytes*8/1e6,
          'two copies with 38 B Ethernet overhead Mbit/s',(SIZE+38)*8*2*RATE/BLOCK/1e6)
    # All legal second differences across 32 independent columns.
    edge = (np.arange(AXES)[None,:] % 7 - 3) * (np.arange(BLOCK)[:,None]*(np.arange(BLOCK)[:,None]-1)//2)
    edge = edge.astype(np.int32)
    np.testing.assert_array_equal(edge,decode(1,encode(1,edge)))
    print('     all second differences from -3 to +3 verified, alternating single-copy loss in synthetic set')
    # Negative controls, no saturation or silent truncation.
    invalid = np.zeros((BLOCK,AXES),np.int32)
    invalid[40,12] = 1000
    broken = bytearray(packet)
    broken[24] |= 7
    for fn,args in [(encode,(0,invalid)),(decode,(seq+1,packet)),(decode,(seq,broken)),
                    (decode,(seq,packet[:-1]))]:
        try:
            fn(*args)
        except ValueError:
            continue
        raise AssertionError('bad input accepted')
    print('     4 negative controls rejected')


if __name__ == '__main__':
    network()
