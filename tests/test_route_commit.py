"""Incremental route commit (engine/chain.c): the first silent block commits the
route with the hook's heavy work deferred; each later silent block runs one
bounded step; the fade-in starts in the block that finishes the last step."""
import ctypes as ct
import math
import os
from pathlib import Path
import sys
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
F64=ct.c_float*64
EQ,GAIN,EMPTY=2,0,255
COMMIT,FADE_IN=3,2   # FROST_ROUTE_COMMIT follows the last fade-out block
class RouteCommitTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=ct.CDLL(str(build(ROOT/('build/route_commit'+('.dll' if os.name=='nt' else '.so')),ROOT/'tests/route_commit_host.c')))
    def route_change(self,steps):
        c=self.c;self.assertEqual(c.rc_init(steps),1);seen=[]
        for b in range(60):
            if b==10:self.assertEqual(c.rc_route(EQ,GAIN),1)
            o=F64();x=F64(*(0.4*math.sin(2*math.pi*196*(64*b+i)/48000) for i in range(64)))
            self.assertEqual(c.rc_block(x,o),1)
            if b>=10:seen.append((c.rc_transition(),max(abs(v) for v in o)))
        return c,seen
    def check(self,steps):
        c,seen=self.route_change(steps)
        commit=[i for i,(tr,_) in enumerate(seen) if tr==COMMIT]
        self.assertEqual(commit,list(range(commit[0],commit[0]+1+steps)))   # one commit block, then one block per step
        for i in commit[1:]:self.assertEqual(seen[i][1],0.0)                 # silent while steps remain
        k=commit[-1]+1
        self.assertEqual(seen[k],(FADE_IN,0.0))                              # the last step's block is silent, then fade-in
        self.assertEqual(seen[k+1][0],FADE_IN);self.assertGreater(seen[k+1][1],0.0)
        self.assertEqual(seen[k+2][0],0);self.assertGreater(seen[k+3][1],0.05)
        self.assertEqual((c.rc_type(0),c.rc_type(1)),(EQ,GAIN))
        self.assertEqual((c.rc_stat(0),c.rc_stat(1),c.rc_stat(3)),(1,1,0))   # hook once, deferred; defer cleared
        self.assertEqual(c.rc_stat(2),1+steps)
        self.assertEqual([c.rc_stat(4+i) for i in range(1+steps)],[0]+[2048]*steps)
    def test_pending_steps_hold_the_commit_phase_then_fade_in(self):
        self.check(3)
    def test_no_pending_work_finishes_in_the_commit_block(self):
        self.check(0)
    def test_route_change_waits_for_the_steps(self):
        c,seen=self.route_change(5)
        self.assertEqual(sum(1 for tr,_ in seen if tr==COMMIT),6)
        self.assertEqual(c.rc_route(EQ,EMPTY),1)   # idle again: accepted
if __name__=='__main__':unittest.main()
