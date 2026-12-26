"""Reproducible bench tests. No flash operations or connections to an external network."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess as sp
import sys

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[2]
OUT=ROOT/'build/pinbus/bench'
OUT.mkdir(parents=True,exist_ok=True)
os.environ.update(OPENBLAS_NUM_THREADS='1', OMP_NUM_THREADS='1', PYTHONDONTWRITEBYTECODE='1')

def call(*args,cwd=HERE):
    print('+',*args,flush=True)
    sp.run(args,cwd=cwd,check=True)

def host():
    cc=os.environ.get('CC','gcc')
    opts=['-O2','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=undefined','-fno-sanitize-recover=all']
    for name,files in [('test',['test.c','motion.c','filters.c']),('fan',['test_fan.c'])]:
        call(cc,*opts,*files,'-o',OUT/name)
        call(OUT/name)
    import struct
    sys.path.insert(0,str(HERE.parent))
    import table
    call(cc,*opts,'../test_data.c','-o',OUT/'parallel')
    images=[]
    for case in ['counter','toggle']:
        image=OUT/(case+'.bin')
        image.write_bytes(table.encode(table.demo(case)))
        if image.stat().st_size!=4096*struct.calcsize('<I'): raise ValueError('invalid table')
        images.append(image)
    call(OUT/'parallel',*images)
    for speed in ([],['-DDIV104']):
        for mixed in ([],['-DMIXED']):
            call(cc,*opts,'-DHOST',*mixed,*speed,'test_lanes.c','-o',OUT/'lanes')
            call(OUT/'lanes')
    call(sys.executable,'-B','stimulus.py')
    for tag,flags in [('uart',[]),('mixed',['-DMIXED'])]:
        call(cc,*opts,*flags,'test_image.c','filters.c','-o',OUT/'image')
        call(OUT/'image',OUT/(tag+'-samples.bin'),OUT/'lsb-samples.bin')
    call(cc,*opts,'-fPIC','-shared','motion.c','filters.c','-o',OUT/'probe.so')
    for script in ('model.py','phase.py','exercise.py'):
        call(sys.executable,'-B',script)

def rtl():
    call(os.environ.get('CC','gcc'),'-std=c11','-Wall','-Werror','planes.c','-o',OUT/'planes')
    (OUT/'planes.mem').write_bytes(sp.check_output([OUT/'planes']))
    call('verilator','--binary','--timing','-CFLAGS','-std=c++20','--top-module','tb',
         '--Mdir',OUT/'sim','-j','4','logic.sv','tb.sv')
    call(OUT/'sim/Vtb',cwd=OUT)
    ys=shutil.which('yosys') or 'yowasp-yosys'
    for top in ['burst_check','duplex','affine24']:
        with (OUT/(top+'.log')).open('wb') as out:
            sp.run([ys,'-p',f'read_verilog -sv logic.sv; synth -top {top}; check -assert; stat'],
                   stdout=out,cwd=HERE,check=True)
        print(top,'generic synthesis and structural check OK',flush=True)

def xc():
    sys.path.insert(0,str(ROOT/'tools'))
    from mcu import resolve_dsc_toolchain
    cc,pack,_,script=resolve_dsc_toolchain('DSPIC33AK_MP_DFP_ROOT','p33AK512MPS512.gld')
    for label,options in [('single',[]),('mixed',['-DMIXED'])]:
        elf=OUT/('probe-'+label+'.elf')
        elf.unlink(missing_ok=True)
        call(cc,'-mcpu=33AK512MPS512','-mdfp='+str(pack),'-O3','-Wall','-Werror',
             *options,'link_probe.c','motion.c','filters.c','-Wl,--script='+str(script),'-o',elf)
        if not elf.is_file(): raise RuntimeError('link produced no image')

def analog():
    for flags in ([],['--low-drive']):
        result=sp.check_output([sys.executable,'-B','../duplex.py','--sweep','--extra','128',
                                '--step-ps','25',*flags],cwd=HERE,text=True)
        print(result,flush=True)
        if 'corners 64 bits 24576 violations 0 ' not in result:
            raise ValueError('analog aperture budget')

if __name__=='__main__':
    if not __debug__ or os.environ.get('PYTHONOPTIMIZE'): raise SystemExit('assertions required')
    jobs=dict(host=host,rtl=rtl,analog=analog)
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('job',choices=['all','xc',*jobs],nargs='?',default='host')
    job=parser.parse_args().job
    if job=='xc': xc()
    for name,f in jobs.items():
        if job in (name,'all'): f()
    print(job, 'checks complete. Physical HIL not run.')
