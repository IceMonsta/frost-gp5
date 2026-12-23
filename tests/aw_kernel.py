"""Shared loader for the bare-kernel Airwindows hosts (tests/<name>_host.c): build the
shared library and run it per sample or in settled blocks."""
import ctypes as ct,math,os,struct,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
FS=48000
def sine(n,f,a=.3,start=0):return [0.0]*start+[a*math.sin(2*math.pi*f*i/FS) for i in range(n)]
def bits(x):return [struct.pack('<f',v) for v in x]
def rms(x):return math.sqrt(sum(v*v for v in x)/len(x)) if x else 0.0
def f32(v):return struct.unpack('<f',struct.pack('<f',v))[0]
class Kernel:
    def __init__(self,name,prefix,nparams):
        self.c=c=ct.CDLL(str(build(ROOT/('build/%s_tests.dll'%name if os.name=='nt' else 'build/%s_tests.so'%name),ROOT/('tests/%s_host.c'%name))))
        F=ct.POINTER(ct.c_float);self.n=nparams
        self.reset=getattr(c,prefix+'_reset');self.reset.argtypes=[];self.reset.restype=None
        self.sample=getattr(c,prefix+'_sample');self.sample.argtypes=[F,F,ct.c_uint,F];self.sample.restype=None
        self.block=getattr(c,prefix+'_block');self.block.argtypes=[F,F,ct.c_uint,F,ct.c_uint];self.block.restype=None
    def run(self,x,p,chunk=0):
        self.reset();n=len(x)
        xa=(ct.c_float*n)(*x);ya=(ct.c_float*n)();pa=(ct.c_float*self.n)(*p)
        if chunk:self.block(xa,ya,n,pa,chunk)
        else:self.sample(xa,ya,n,pa)
        return list(ya)
