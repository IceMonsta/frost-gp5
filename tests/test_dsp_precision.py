"""Numerical curve regressions; no physical sound claims."""
import ctypes as ct
import math
import os
from pathlib import Path
import sys
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build

def f32(v):return ct.c_float(v).value
def area(x):
    # Stable independent antiderivative for small positive arguments.
    return sum((-1)**k*x**k/k for k in range(2,20)) if x<.1 else x-math.log1p(x)

class DspPrecisionTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=ct.CDLL(str(build(ROOT/('build/dsp_precision'+('.dll' if os.name=='nt' else '.so')),ROOT/'tests/dsp_precision_host.c')))
        cls.c.dp_germanium.argtypes=[ct.c_float,ct.c_float];cls.c.dp_germanium.restype=ct.c_float
        cls.c.dp_biased_pair.argtypes=[ct.POINTER(ct.c_float),ct.c_float]
    def test_biased_triodes_preserve_tiny_derivative_and_original_rails(self):
        def clip(x):return math.copysign(1,x) if abs(x)>=3 else x*(27+x*x)/(27+9*x*x)
        for b in (0.,.06,.10,.20):
            bias=f32(b);K=27+9*bias*bias
            derivative=(729-162*bias*bias+9*bias**4)/(K*K)
            for magnitude in (1e-12,1e-10,1e-8):
                x=(ct.c_float*2)(magnitude,-magnitude);self.c.dp_biased_pair(x,bias)
                self.assertLess(abs(x[0]/magnitude-derivative),2e-6)
                self.assertLess(abs(x[1]/(-magnitude)-derivative),2e-6)
            for v in (-12.,-3.1,-1.,0.,1.,3.1,12.):
                x=(ct.c_float*2)(v,-v);self.c.dp_biased_pair(x,bias)
                for a,y in zip((v,-v),x):self.assertLess(abs(y-(clip(a+bias)-clip(bias))),4e-7)
    def test_germanium_adaa_does_not_quantize_quiet_segments_to_zero(self):
        for exponent in range(2,13):
            x=f32(10**-exponent);p=f32(.9*x);ref=(area(x)-area(p))/(x-p)
            y=self.c.dp_germanium(x,p);self.assertGreater(y,0)
            self.assertLess(abs(y-ref)/ref,3e-6)
            self.assertEqual(self.c.dp_germanium(-x,-p),-y)
            self.assertEqual(self.c.dp_germanium(x,-x),0)

if __name__=='__main__':unittest.main()
