"""Run a hidden native window. Capture only its own 960 x 660 bitmap."""
import binascii
import json
import os
from pathlib import Path
import platform
import statistics
import struct
import subprocess
import sys
import tempfile
import threading
import time
import zlib


def png(source, target, width=960, height=660):
    def chunk(tag, data):
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', binascii.crc32(tag + data))
    raw = source if isinstance(source,bytes) else source.read_bytes()
    assert len(raw) == width * height * 4
    rgb = bytearray(width * height * 3)
    for c in range(3):
        rgb[c::3] = raw[2-c::4]
    stride = width*3
    lines = b''.join(b'\0' + rgb[i:i+stride] for i in range(0, len(rgb), stride))
    target.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>2I5B',width,height,8,2,0,0,0))
                       + chunk(b'IDAT',zlib.compress(lines)) + chunk(b'IEND',b''))



win=os.name=='nt'
exe=Path('DiskEye.exe' if win else os.environ.get('DISKEYE_APP','DiskEye.app')+'/Contents/MacOS/DiskEye').resolve()
platform_id='win' if win else 'mac'
folder=r'C:\Windows\System32' if win else '/System/Library/Frameworks'
large=r'C:\Windows\WinSxS' if win else '/System/Library'
volume='C:\\' if win else '/System/Volumes/Data'

def run(paths,frame=False):
    with tempfile.TemporaryDirectory(prefix="diskeye-test-") as d:
        env=os.environ.copy()
        if frame: env['DISK_STUDY_FRAME']='1'
        t=time.perf_counter()
        with subprocess.Popen([str(exe),'--probe',*paths],cwd=d,env=env,stdout=subprocess.PIPE) as p:
            guard=threading.Timer(130,p.kill)
            guard.start()
            try:
                line=p.stdout.readline()
                ready=(time.perf_counter()-t)*1000
                result=p.stdout.readline()
                if p.wait()!=0 or not result:
                    raise RuntimeError((line,result,p.returncode))
            finally:
                guard.cancel()
        info=dict(ready_ms=round(ready,2),**json.loads(line),**json.loads(result))
        if frame:png(Path(d)/'frame.bgra',Path(('preview' if frame is True else frame)+'-'+platform_id+'.png'))
        assert info['state']==(2 if paths[-1]=='--cancel' else 1),info
        if paths[-1]=='--cancel':
            assert info['active_stop'] and info['files'] and info['bytes'] and info['stop_ms']>0
        return info

def verify_links(root, f):
    ino=f.stat().st_ino
    def packet(rel):
        p=str(rel).encode('utf-16-le' if win else 'utf-8')
        return struct.pack('<QQQ',ino&((1<<64)-1),ino>>64,len(p))+p
    def ask(*names,code=0):
        p=subprocess.run([str(exe),'--verify',str(root.resolve())],
                         input=b''.join(map(packet,names)),stdout=subprocess.PIPE,timeout=10)
        assert p.returncode==code,p.returncode
        return list(struct.iter_unpack('<QII',p.stdout))
    names=[f.relative_to(root),Path('café/naïve/résumé/path 2.bin'),Path('rôle/façade 3.bin')]
    replies=ask(*names)
    assert replies==[(65536,0,3)]*3,replies
    (root/names[2]).unlink()
    (root/names[2]).write_bytes(b'new')
    replies=ask(names[0],names[2],Path('missing'))
    assert replies==[(65536,0,2),(0,3,0),(0,1,0)],replies
    assert not ask(Path('../escape'),code=3)
    if not win:assert ask(Path('rôle/back'))==[(0,4,0)]
    return dict(confirmed=3,after_unlink=2,replaced=True,missing=True,parent_rejected=True)

def panels():
    try:
        for name in ['issues','reason','groups','links']:
            os.environ['DISK_STUDY_PANEL']=name
            run([folder],name)
            print(name,'OK',flush=True)
    finally:
        os.environ.pop('DISK_STUDY_PANEL',None)

def fixture():
    with tempfile.TemporaryDirectory(prefix='diskeye-links-') as d:
        root=Path(d)
        for name in ['photos/été','café/naïve/résumé','rôle']: (root/name).mkdir(parents=True)
        f=root/'photos/été/test 1.bin'
        f.write_bytes(b'0'*65536)
        os.link(f,root/'café/naïve/résumé/path 2.bin')
        os.link(f,root/'rôle/façade 3.bin')
        (root/'rôle/file.bin').write_bytes(b'2'*32768)
        if not win: os.symlink(root,root/'rôle/back')
        r=run([str(root.resolve())])
        assert (r['files'],r['folders'],r['links'],r['repeats'],r['logical'])==(4,6,1,2,229376),r
        assert r['issues']==int(not win),r
        r['verification']=verify_links(root,f)
        return r

def main():
    mode=sys.argv[1] if len(sys.argv)>1 else 'folders'
    report=dict(system=platform.platform(),binary=exe.stat().st_size,mode=mode,results=[])
    def go(label,paths,frame=False):
        info=run(paths,frame)
        print(label,info,flush=True)
        report['results'].append(dict(test=label,**info))
        Path(platform_id+'-'+mode+'.json').write_text(json.dumps(report,indent=2)+'\n')
        return info
    if mode=='volume':
        for i in range(5):
            go('volume',[volume])
    else:
        report['links']=fixture()
        for i in range(5):
            go('folder',[folder],i==0)
        if win:
            go('large',[large])
            import runpy
            scan=runpy.run_path(str(Path(__file__).resolve().parent.parent/'reader'/'verify-win.py'))['scan']
            for name in ('System32','WinSxS'):
                stats,codes=scan(name)
                Path(name.lower()+'-check.json').write_text(json.dumps(dict(stats=stats,codes=codes),indent=2)+'\n')
        if not go('switch',[large,folder])['active_stop']:raise RuntimeError('source finished before switch')
        go('cancel',[large,'--cancel'])
if __name__=='__main__':main()
