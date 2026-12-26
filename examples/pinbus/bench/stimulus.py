"""1 MHz, little endian 32-bit fixture inputs. D16 = external sync."""
import numpy as np
from pathlib import Path
OUT=Path(__file__).resolve().parents[3]/'build/pinbus/bench'
OUT.mkdir(parents=True,exist_ok=True)

def message(lane,k):
    return ((lane*29+k*71)^0xa5)&255

def streams(mixed):
    t=np.arange(20000)
    w=np.zeros(len(t),dtype='<u4')
    w[t>=1000]=65536
    for lane in range(16):
        baud=[115200,57600,38400,19200][lane%4 if mixed else 0]
        bit=(t-1750-3*lane)*baud//1000000
        symbol=np.ones(len(t),dtype=np.uint32)
        for i in range(16):
            value=message(lane,i)
            symbol[bit==i*10]=0
            for k in range(8):
                symbol[bit==i*10+k+1]=(value>>k)&1
        w |= symbol<<lane
    return w

def affine():
    w=np.zeros(20000,dtype='<u4')
    w[1000:]=65536
    for j in range(32):
        a,x=(j+1)*123457,(j+19)*654321
        for k in range(24):
            t=1750+20*(24*j+k)
            w[t:t+20]|=((a>>k)&1)|(((x>>k)&1)<<1)|(8 if k==0 else 0)
            w[t+5:t+15]|=4
    return w

if __name__=='__main__':
    # Exact FP/104 period. Start-offset sweep from 0 to 99.75 us after sync.
    for tag,w in [('uart',streams(False)),('mixed',streams(True)),('lsb',affine())]:
        w.tofile(OUT/(tag+'.bin'))
        with (OUT/(tag+'-samples.bin')).open('wb') as fh:
            for delay in range(0,400,7):
                indices=1000+(delay*3+np.arange(16384)*13)//12
                w[indices].astype('<u2').tofile(fh)
