"""Actual filesystem events. Only small, disposable trees created here are changed."""
import os, shutil, subprocess, tempfile, time
from pathlib import Path

exe=Path('check-watch.exe' if os.name=='nt' else 'check-watch').resolve()
fields='status reads batches changes files dirs links total logical errors view paints first_ms cpu_ms rss'.split()
with tempfile.TemporaryDirectory(prefix='map-watch-') as tmp:
    base=Path(tmp).resolve()
    root=base/'tree'
    other=base/'other'
    a,b=root/'A',root/'B'
    deep=a/'Café'/'deep'
    deep.mkdir(parents=True)
    b.mkdir()
    other.mkdir()
    for i in range(16):
        (deep/f'inactive{i}').mkdir()
    blob=b'x'*4096
    (deep/'retained').write_bytes(blob)
    p=subprocess.Popen([str(exe),str(root),str(other)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True)
    last={}
    def check(name,wait=850,**expected):
        p.stdin.write(f'{wait}\n')
        p.stdin.flush()
        raw=p.stdout.readline().strip()
        got=dict(zip(fields,map(float,raw.split())))
        assert len(got)==len(fields),(name,raw,p.poll())
        reads=got['reads']-(0 if wait==-1 else last.get('reads',0))
        print('%s reads=%d changes=%d first_ms=%.1f cpu_ms=%.3f rss=%d'%(name,reads,got['changes'],got['first_ms'],got['cpu_ms'],got['rss']),flush=True)
        for k,v in dict({'status':1},**expected).items():
            assert got[k]==v,(name,k,v,got)
        last.update(got)
        return reads
    def settle(name,limit=40,**expected):
        """Wait until the map shows the expected numbers. Returns seconds and folders read."""
        start=time.time();before=last['reads']
        while True:
            p.stdin.write('400\n');p.stdin.flush()
            got=dict(zip(fields,map(float,p.stdout.readline().split())))
            assert got['status']==1,(name,got)
            if all(got[k]==v for k,v in expected.items()):break
            assert time.time()-start<limit,(name,expected,got)
        last.update(got)
        took=time.time()-start
        print('%s settled in %.1f s, reads=%d'%(name,took,got['reads']-before),flush=True)
        return took,got['reads']-before
    try:
        assert p.stdout.readline().strip()=='ready'
        check('ready',650,files=1,dirs=20)
        assert check('idle',3000,paints=0)==0
        f=a/'one.bin'
        f.write_bytes(blob)
        assert check('create',files=2,logical=8192)<=2
        with f.open('ab',buffering=0) as out:
            for i in range(32):out.write(b'y'*128)
        assert check('burst32',logical=12288)<=2
        g=b/'shared.bin'
        os.link(f,g)
        check('hardlink',files=3,links=1,logical=20480)
        with g.open('ab') as out:out.write(blob)
        check('shared-growth',files=3,logical=28672,total=16384,links=1)
        f.unlink()
        check('unlink',files=2,logical=16384,total=16384,links=0)
        check('hold',-5)
        paused=b/'paused'
        paused.write_bytes(blob)
        check('hold-change',files=2,paints=0)
        check('resume',-6,files=3,logical=20480)
        paused.unlink()
        check('unlink-extra',files=2,logical=16384)
        (a/'Café').rename(b/'renamed')
        assert check('move-tree',dirs=20,files=2,logical=16384)<=4
        (b/'renamed'/'deep'/'retained').unlink()
        check('delete-under-renamed',files=1,logical=12288)
        (base/'replacement').write_bytes(blob)
        os.replace(base/'replacement',g)
        check('replace',files=1,logical=4096,total=4096)
        extra=base/'imported'
        (extra/'sub').mkdir(parents=True)
        (extra/'sub'/'new').write_bytes(blob)
        extra.rename(a/'in')
        check('new-subtree',1650,files=2,dirs=22,logical=8192)
        (a/'in').rename(base/'moved-out')
        check('removed-subtree',files=1,dirs=20,logical=4096)
        check('open-target',-3)
        assert last['view']!=0
        check('refresh-keeps-place',-9)
        selected=last['view']
        assert selected!=0
        b.rename(root/'renamed-B')
        check('selected-rename',view=selected,files=1)
        check('home',-4,view=0)
        # Lost notifications: every folder is read again in place, the map stays live.
        assert check('overflow',-2,files=1,dirs=20)==21
        (root/'renamed-B'/'after-overflow').write_bytes(blob)
        check('live-after-overflow',files=2)
        (root/'renamed-B'/'after-overflow').unlink()
        check('unlink-after-overflow',files=1)
        check('switch',-1,status=1,files=0,dirs=0)
        (root/'renamed-B'/'shared.bin').unlink()
        assert check('old-source',750,files=0,paints=0)==0
        (other/'after').write_bytes(blob)
        check('new-source',files=1,logical=4096)
        assert check('idle-again',2000,paints=0)==0
        # Keep the inbox busy across multiple windows. The final event must
        # be applied even if there are no more writes after this burst.
        for _ in range(40):
            with (other/'after').open('ab') as out:
                out.write(b'1'*128)
            time.sleep(.1)
        count=check('continuous',1800,files=1,logical=9216)
        assert 1<=count<=9,count
        assert check('settled',1400,paints=0)==0
        (other/'after').write_bytes(blob)
        assert check('after-quiet',950,files=1,logical=4096)<=2
        # A burst of new folders is followed without a manual refresh.
        def packages(first,count):
            for i in range(first,first+count):
                lib=other/'project'/f'package{i:05}'/'lib'
                lib.mkdir(parents=True)
                (lib/'index.js').write_bytes(b'x')
        packages(0,800)
        settle('burst',files=801,dirs=1601)
        # More changes than the list holds: they pile up while updates are paused.
        check('hold-burst',-5)
        packages(800,2400)
        p.stdin.write('-6\n');p.stdin.flush();p.stdout.readline()
        settle('burst-folded',files=3201,dirs=6401)
        shutil.rmtree(other/'project')
        settle('burst-removed',files=1,dirs=0,errors=0)
        (other/'after').write_bytes(blob*2)
        check('live-after-burst',files=1,logical=8192)
    finally:
        p.stdin.close()
        try:p.wait(timeout=5)
        except subprocess.TimeoutExpired:
            p.kill();p.wait()
        assert p.returncode==0,p.returncode
