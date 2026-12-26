"""Lab-only UDP/IPv4 stimulus and offline/loopback validation. Never issue actuator I/O."""
from ctypes import (CDLL, c_int, c_uint8, c_uint16, c_uint32, c_int32, c_int64,
                    c_uint64, c_void_p, Structure, addressof)
import argparse
from pathlib import Path
import socket
import time

import numpy as np
import model
import phase

HERE=Path(__file__).resolve().parent
OUT=HERE.parents[2]/'build/pinbus/bench'
PORT=38190
N=200

class Store(Structure):
    _fields_=[('x',c_uint16*96),('count',c_uint32),('index',c_uint32)]

class Player(Structure):
    _fields_=[('due',c_uint64),('seq',c_uint32),('axis',c_uint32),
              ('history',c_int32*2),('values',c_int32*100),
              ('valid',c_uint8),('prior',c_uint8),('fault',c_uint8)]


def load():
    lib=CDLL(str(OUT/'probe.so'))
    for fn,args in [
        (lib.pack_block,[c_void_p,c_uint32,c_void_p]),
        (lib.unpack_axis,[c_void_p,c_uint32,c_uint32,c_void_p,c_uint32]),
        (lib.align_scan,[c_void_p]*4),
        (lib.offer,[c_void_p,c_void_p,c_uint32,c_uint64]),
        (lib.advance,[c_void_p,c_uint64,c_void_p])]:
        fn.argtypes=args
        fn.restype=c_int
    return lib


def generate(lib):
    src=model.trajectory().reshape(N,100,32)
    frames=[]
    for seq,a in enumerate(src):
        buf=(c_uint8*1456)()
        assert lib.pack_block(buf,seq,a.ctypes.data)==0
        wire=bytes(buf)
        assert wire==model.encode(seq,a)
        frames.append(wire)
    return frames,src


def verify_adc(lib):
    if phase.header()!=(HERE/'coeff.h').read_text():
        raise ValueError('coefficient drift')
    x=np.random.default_rng(111).integers(0,4096,(1024,8),dtype=np.uint16)
    s=Store()
    ref=np.array([[phase.design(i,lag,reg) for i in range(7,-1,-1)]
                  for lag,reg in ((7,1e-8),(0,1e-6))])
    results=np.zeros((2,8),dtype=np.int64)
    for n,row in enumerate(x):
        ok=lib.align_scan(addressof(s),row.ctypes.data,results[0].ctypes.data,results[1].ctypes.data)
        assert ok==int(n>=11)
        if ok:
            want=(ref*x[n-11:n+1][::-1].T).sum(axis=-1)
            np.testing.assert_array_equal(results,want)
    print('11 16208 exact signed Q16 dot products, 12-bit conversion data')
    time_us=np.arange((500+11)*8).reshape(-1,8)
    x=np.rint(2048+1700*np.sin(2*np.pi*5000*time_us*1e-6+.46)).astype(np.uint16)
    s=Store()
    output=[]
    for row in x:
        if lib.align_scan(addressof(s),row.ctypes.data,results[0].ctypes.data,results[1].ctypes.data)==1:
            output.append(results.copy())
    y=np.array(output,dtype=np.float64)/65536
    for tag,signals in [('original',x[11:]),('early',y[:,0]),('late',y[:,1])]:
        spectrum=np.fft.rfft(signals,axis=0)
        spread=np.ptp(np.angle(spectrum[20],deg=True))
        print('11 5 kHz quantized example',tag,'phase span deg',round(float(spread),6))
        if tag!='original': assert spread<0.15



def loopback(lib,frames,src):
    # No physical interface. Drop alternating replicas and retain some pairs.
    players=[Player(due=100,axis=k) for k in range(32)]
    result=np.empty(100,dtype=np.int32)
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as tx, socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as rx:
        rx.bind(('127.0.0.1',0)); rx.settimeout(2)
        for seq,frame in enumerate(frames):
            for j in range(2):
                assert tx.sendto(frame,rx.getsockname())==1456
                payload=rx.recv(1457)
                if seq%3==j: continue
                for p in players:
                    rc=lib.offer(addressof(p),payload,len(payload),seq*100+1+j)
                    assert rc==(1 if j and seq%3==2 else 0)
            for p in players:
                assert lib.advance(addressof(p),seq*100+100,result.ctypes.data)==0
                assert np.array_equal(result,src[seq,:,p.axis])
    print('09 UDP loopback 400 datagrams, 32 axes x 20000 values at logical ticks, both C/Python exact')
    (OUT/'mailbox.bin').write_bytes(b''.join(frames[:2]))
    np.ascontiguousarray(src[:2,:,0],dtype='<i4').tofile(OUT/'axis0.bin')


def udp(mode,local,peer,frames,lib,src):
    # No discovery. Bind to addresses supplied for this isolated fixture only.
    local=socket.inet_ntoa(socket.inet_aton(local))
    peer=socket.inet_ntoa(socket.inet_aton(peer))
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as sock:
        sock.bind((local,PORT))
        sock.connect((peer,PORT))
        if mode=='send':
            t=time.monotonic_ns()+10_000_000
            worst=0
            for frame in frames:
                for _ in (0,1):
                    wait=t-time.monotonic_ns()
                    if wait>0: time.sleep(wait*1e-9)
                    slip=time.monotonic_ns()-t
                    if slip>=2_500_000: raise TimeoutError('missed transmit slot')
                    worst=max(worst,slip)
                    if sock.send(frame)!=len(frame): raise OSError('short send')
                    t+=2_500_000
            print('400 sends; max host scheduling slip ns',worst)
        else:
            counts=[0]*N
            decoded=np.empty(100,dtype=np.int32)
            t0=None
            last=time.monotonic()+15
            for _ in range(2*N):
                remaining=last-time.monotonic()
                if remaining<=0: break
                sock.settimeout(remaining)
                try: wire=sock.recv(1457)
                except TimeoutError: break
                t=time.monotonic_ns()
                if t0 is None:
                    t0=t
                    last=time.monotonic()+2
                seq=int.from_bytes(wire[4:8],'little')
                if seq>=N or wire!=frames[seq] or counts[seq]==2:
                    raise ValueError('unexpected sequence, payload or extra copy')
                if not counts[seq] and t-t0>=(seq+1)*5_000_000:
                    raise TimeoutError(f'late relative block {seq}')
                if not counts[seq]:
                    # Verify a receiver axis per block. No actuator I/O.
                    if lib.unpack_axis(decoded.ctypes.data,seq,0,wire,len(wire)) or not np.array_equal(decoded,src[seq,:,0]):
                        raise ValueError('decoder mismatch')
                counts[seq]+=1
            print('copies received',sum(counts),'missing blocks',counts.count(0))
            if not min(counts): raise ValueError('unrecoverable block loss')
            if sum(counts)<2*N: print('DEGRADED single-copy losses')

if __name__=='__main__':
    if not __debug__: raise RuntimeError('assertions required')
    opt=argparse.ArgumentParser(description=__doc__)
    opt.add_argument('mode',choices=['test','send','receive'],nargs='?',default='test')
    opt.add_argument('--local')
    opt.add_argument('--peer')
    a=opt.parse_args()
    lib=load()
    frames,src=generate(lib)
    if a.mode=='test':
        loopback(lib,frames,src)
        verify_adc(lib)
    elif a.local and a.peer: udp(a.mode,a.local,a.peer,frames,lib,src)
    else: opt.error('explicit --local and --peer IPv4 addresses required')
