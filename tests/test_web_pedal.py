"""web/pedal.js (the site's pedal code): the amp model files of a pedal on regular
Frost (tests/amp_records.py), which the site still serves, the check of a model's
values, and the SysEx framing against tools' gp5_proto. Skips without Node.js."""
import json,shutil,subprocess,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
import amp_records as B
import pedal_files as F
from amp_records import model
@unittest.skipUnless(shutil.which('node'),'Node.js not installed')
class WebPedalTests(unittest.TestCase):
    def setUp(self):self.old=B.OldPedal();(ROOT/'build').mkdir(exist_ok=True)
    def run_js(self,*ops,drop_every=0):
        p=subprocess.Popen(['node',str(ROOT/'tests/js/files_proxy.mjs'),*ops],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True)
        n=0
        while True:
            line=p.stdout.readline()
            if not line:raise AssertionError('proxy ended early')
            m=json.loads(line)
            if 'done' in m:p.stdin.close();p.wait(10);p.stdout.close();return m['done']
            n+=1;r=None if drop_every and n%drop_every==0 else self.old.host(bytes.fromhex(m['q']))
            p.stdin.write(json.dumps({'r':r.hex() if r is not None else None})+'\n');p.stdin.flush()
    def rec(self,name,gain):
        p=ROOT/f'build/web_{name}.fcm';r=B.pack_record(name,model(gain=gain));p.write_bytes(r);return p,r
    def test_js_add_list_remove_as_the_pedal_reads_them(self):
        pa,ra=self.rec('JCM800',2.0);pb,rb=self.rec('PLEXI',1.2)
        d=self.run_js(f'add:1:{pa}',f'add:2:{pb}',f'add:1:{pb}',drop_every=7)    # every 7th reply lost: retried
        self.assertEqual(d['who'],{'platform':[0,2,1],'firmware':'frost','storage':4})
        self.assertEqual({k:v['label'] for k,v in d['models'].items()},{'1':'PLEXI','2':'PLEXI'})
        self.assertEqual(d['used'],2);self.assertEqual(bytes.fromhex(d['download1']),rb)
        # the Python tool reads the same flash identically
        self.assertEqual(sorted(f['name'] for f in self.old.pedal().files()),['amp-01','amp-02'])
        self.assertEqual((self.old.amp(1),self.old.file(F.AMP_FIRM,'amp-01')),('PLEXI',rb))
        d=self.run_js('remove:2');self.assertEqual(list(d['models']),['1']);self.assertEqual(d['remove2'],1)
    def test_unusable_model_values_are_refused(self):
        cases=B.crafted();src='\n'.join(r.hex() for _,r,_ in cases)
        out=subprocess.run(['node',str(ROOT/'tests/js/amp_record_check.mjs')],input=src,cwd=ROOT,check=True,capture_output=True,text=True)
        self.assertEqual(dict(zip([n for n,_,_ in cases],json.loads(out.stdout))),{n:ok for n,_,ok in cases})
    def test_sysex_framing_matches_the_python_protocol(self):
        tools=next(iter(sorted(ROOT.glob('build/gp5-line31*-adc/tools'))+sorted(ROOT.glob('.deps/OpenGP5/tools'))),None)
        if tools is None or not (tools/'gp5_proto.py').exists():self.skipTest('platform gp5_proto.py not staged')
        sys.path.insert(0,str(tools));import gp5_proto as G
        js="import {buildSysex,parseSysex} from './web/pedal.js';const a=buildSysex([0x7e,0x05,0,0xf0,0x13,0,64]);console.log(Buffer.from(a).toString('hex'),Buffer.from(parseSysex(a)).toString('hex'))"
        out=subprocess.run(['node','--input-type=module','-e',js],cwd=ROOT,capture_output=True,text=True,check=True).stdout.split()
        self.assertEqual(bytes.fromhex(out[0]),G.build_sysex(G.CLASS_CMD,0,[0x7e,0x05,0,0xf0,0x13,0,64]));self.assertEqual(out[1],'7e0500f0130040')
if __name__=='__main__':unittest.main()
