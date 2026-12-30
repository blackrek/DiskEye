"""Smoke checks of a finished program, the same file that is published.

python smoke.py <program>            scan a small tree and compare the numbers
    --window                         also open its window and close it, on Windows with its menu and its questions
    --disks                          also scan FAT32, exFAT and other small disk images
    --install accepted|refused       also run the installer of this repository with this build

<program> is DiskEye.exe or DiskEye.app. Disk images on Windows need an administrator.
Everything is created in a temporary folder. With --install the program stays installed.
"""
import argparse, contextlib, ctypes, functools, hashlib, http.server, json, os, plistlib, shutil, string, subprocess, sys, tempfile, threading, time
from pathlib import Path

WINDOWS=os.name=='nt'
HERE=Path(__file__).resolve().parent
# Whole blocks of 64 KB: the size on disk is then the same on every file system.
BLOCK=65536
FILES={'one.bin':3,'Caf\u00e9/a name with spaces.dat':5,'Caf\u00e9/deep/deeper/two.bin':2,'\u65e5\u672c\u8a9e/three.bin':1,'x'*90+'/'+'y'*120+'.bin':4}

def binary(program):
    return program/'Contents'/'MacOS'/'DiskEye' if program.suffix=='.app' else program
def make_tree(at):
    for name,blocks in FILES.items():
        file=at/name
        file.parent.mkdir(parents=True,exist_ok=True)
        file.write_bytes(os.urandom(BLOCK)*blocks)
    (at/'empty').mkdir()
    return {'files':len(FILES),'folders':6,'bytes':sum(FILES.values())*BLOCK}
def probe(program,folder):
    """The numbers of the map for this folder, taken without a window."""
    with tempfile.TemporaryDirectory() as work:
        run=subprocess.run([str(binary(program)),'--probe',str(folder)],cwd=work,stdout=subprocess.PIPE,timeout=60)
    lines=[json.loads(line) for line in run.stdout.decode().splitlines() if line.startswith('{') and 'finish_ms' in line]
    assert run.returncode==0 and lines,(folder,run.returncode,run.stdout[-500:])
    return {key:lines[0][key] for key in ('files','folders','bytes')}
def scan(program,folder,expected,name):
    got=probe(program,folder)
    assert got==expected,f'{name}: {got}, expected {expected}'
    print(f'{name}: OK, {got}',flush=True)

# The window of the program, found by its process.
def windows_of(pid):
    if WINDOWS:
        user=ctypes.windll.user32;found=[]
        @ctypes.WINFUNCTYPE(ctypes.c_bool,ctypes.c_void_p,ctypes.c_void_p)
        def visit(window,_):
            owner=ctypes.c_ulong()
            user.GetWindowThreadProcessId(ctypes.c_void_p(window),ctypes.byref(owner))
            if owner.value==pid and user.IsWindowVisible(ctypes.c_void_p(window)):found.append(window)
            return True
        user.EnumWindows(visit,None)
        return found
    graphics=ctypes.CDLL('/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics')
    core=ctypes.CDLL('/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation')
    pointer=ctypes.c_void_p
    graphics.CGWindowListCopyWindowInfo.restype=pointer
    core.CFArrayGetCount.argtypes=[pointer];core.CFArrayGetCount.restype=ctypes.c_long
    core.CFArrayGetValueAtIndex.argtypes=[pointer,ctypes.c_long];core.CFArrayGetValueAtIndex.restype=pointer
    core.CFDictionaryGetValue.argtypes=[pointer,pointer];core.CFDictionaryGetValue.restype=pointer
    core.CFNumberGetValue.argtypes=[pointer,ctypes.c_long,pointer]
    key=pointer.in_dll(graphics,'kCGWindowOwnerPID')
    # Windows on the screen, without the desktop.
    windows=pointer(graphics.CGWindowListCopyWindowInfo(1|16,0))
    found=[]
    for i in range(core.CFArrayGetCount(windows) if windows else 0):
        owner=ctypes.c_int()
        core.CFNumberGetValue(core.CFDictionaryGetValue(core.CFArrayGetValueAtIndex(windows,i),key),3,ctypes.byref(owner))
        if owner.value==pid:found.append(i)
    return found
def close(pid,window):
    if WINDOWS:
        ctypes.windll.user32.PostMessageW(ctypes.c_void_p(window),0x10,0,0)
        return
    # The same request as Quit in the Dock.
    ctypes.CDLL('/System/Library/Frameworks/AppKit.framework/AppKit')
    objc=ctypes.CDLL('/usr/lib/libobjc.dylib')
    objc.objc_getClass.restype=objc.sel_registerName.restype=ctypes.c_void_p
    send=ctypes.cast(objc.objc_msgSend,ctypes.CFUNCTYPE(ctypes.c_void_p,ctypes.c_void_p,ctypes.c_void_p,ctypes.c_int))
    app=send(objc.objc_getClass(b'NSRunningApplication'),objc.sel_registerName(b'runningApplicationWithProcessIdentifier:'),pid)
    assert app,'the system does not know the program'
    send(app,objc.sel_registerName(b'terminate'),0)
def window(program,folder,name):
    """Start the program as a user does, wait for its window, let it scan and close it."""
    run=subprocess.Popen([str(binary(program)),str(folder)])
    try:
        start=time.time()
        while not (seen:=windows_of(run.pid)):
            assert run.poll() is None,f'{name}: the program ended with {run.returncode}'
            assert time.time()-start<30,f'{name}: no window in 30 s'
            time.sleep(.1)
        shown=time.time()-start
        time.sleep(2)
        assert run.poll() is None,f'{name}: the program ended with {run.returncode}'
        close(run.pid,seen[0])
        code=run.wait(timeout=15)
        assert code==0,f'{name}: exit code {code}'
        print(f'{name}: OK, shown in {shown:.1f} s and closed',flush=True)
    finally:
        if run.poll() is None:run.kill()

def menus(program,work):
    """Open the menu of a file in the real window and answer the question about its deletion, first with no and then with yes."""
    user=ctypes.windll.user32
    user.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
    user.FindWindowExW.restype=user.GetForegroundWindow.restype=ctypes.c_void_p
    folder=work/'menus';folder.mkdir()
    file=folder/'erase.bin';file.write_bytes(bytes(BLOCK))
    run=subprocess.Popen([str(program),str(folder)],env={**os.environ,'DISK_STUDY_SETTINGS':str(work/'menus.txt')})
    def wait(what,found,seconds=10):
        end=time.time()+seconds
        while not (answer:=found()):
            assert run.poll() is None,f'menus: the program ended with {run.returncode}'
            assert time.time()<end,f'menus: {what}'
            time.sleep(.05)
        return answer
    def popup(kind):
        """The window of this kind that belongs to the program."""
        at=None
        while at:=user.FindWindowExW(None,ctypes.c_void_p(at),kind,None):
            if at in windows_of(run.pid):return at
    def press(window,*keys):
        for key in keys:user.PostMessageW(ctypes.c_void_p(window),0x100,key,1)
    try:
        main=wait('no window',lambda:windows_of(run.pid),30)[0]
        time.sleep(2)
        if os.environ.get('CI'):user.SetForegroundWindow(ctypes.c_void_p(main))
        front=user.GetForegroundWindow()
        if front and front!=main and not os.environ.get('CI'):
            print('menus: skipped, another program is in front',flush=True);close(run.pid,main);run.wait(timeout=15);return
        area=(ctypes.c_long*4)();user.GetClientRect(ctypes.c_void_p(main),area)
        scale=user.GetDpiForWindow(ctypes.c_void_p(main))/96
        # The first row of the list, which stands at the right.
        row=int(155*scale)<<16|int(area[2]-150*scale)
        for agree in (False,True):
            user.PostMessageW(ctypes.c_void_p(main),0x204,2,row);user.PostMessageW(ctypes.c_void_p(main),0x205,0,row)
            wait('no menu',lambda:popup('DiskEyeMenu'))
            press(main,0x26,0x0d)   # the last command, which deletes without the bin
            question=wait('no question',lambda:popup('DiskEyeQuestion'))
            press(question,*((0x09,0x0d) if agree else (0x0d,)))
            wait('the question stays',lambda:not popup('DiskEyeQuestion'))
            if agree:wait('the file is still there',lambda:not file.exists())
            else:
                time.sleep(.5);assert file.exists(),'menus: the file is deleted without an agreement'
        time.sleep(.5);close(run.pid,main)
        assert (code:=run.wait(timeout=15))==0,f'menus: exit code {code}'
        print('menus: OK',flush=True)
    finally:
        if run.poll() is None:run.kill()

@contextlib.contextmanager
def disk_images(work):
    """Small disks with other file systems: pairs of a name and a folder."""
    if WINDOWS:
        used=ctypes.windll.kernel32.GetLogicalDrives()
        letters=[c for i,c in enumerate(string.ascii_uppercase) if not used>>i&1 and c>'F'][:3]
        kinds=dict(zip(letters,('fat32','exfat','ntfs')))
        image=work/'disks.vhdx'
        def diskpart(text):
            script=work/'diskpart.txt';script.write_text(text)
            run=subprocess.run(['diskpart','/s',str(script)],stdout=subprocess.PIPE,timeout=120)
            assert run.returncode==0,run.stdout.decode('utf-8','replace')
        parts=''.join(f'create partition primary size=100\nformat fs={kind} quick label=TEST\nassign letter={letter}\n' for letter,kind in kinds.items())
        diskpart(f'create vdisk file="{image}" maximum=400 type=expandable\nattach vdisk\nconvert mbr\n{parts}')
        try:yield [(kind,Path(letter+':\\')) for letter,kind in kinds.items()]
        finally:diskpart(f'select vdisk file="{image}"\ndetach vdisk\n')
        return
    points=[]
    try:
        for kind,name in (('MS-DOS FAT32','fat32'),('ExFAT','exfat'),('HFS+','hfs'),('Case-sensitive APFS','apfs')):
            image=work/(name+'.sparseimage');point=work/name
            subprocess.run(['hdiutil','create','-quiet','-size','100m','-type','SPARSE','-fs',kind,'-volname','TEST',str(image)],check=True,timeout=120)
            point.mkdir()
            subprocess.run(['hdiutil','attach','-quiet','-nobrowse','-mountpoint',str(point),str(image)],check=True,timeout=120)
            points.append((name,point))
        yield points
    finally:
        for name,point in points:
            subprocess.run(['hdiutil','detach','-quiet','-force',str(point)],timeout=60)
def deletion(actions,root,name):
    run=subprocess.run([str(actions),'--simple',str(root)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=60)
    assert run.returncode==0,(name,run.stdout.decode('utf-8','replace'))
    print(f'{name}, deletion: OK',flush=True)
def whole(program,root,least,name):
    got=probe(program,root)
    assert got['files']>=least['files'] and got['bytes']>=least['bytes'],(name,got)
    print(f'{name}, the whole disk: OK, {got}',flush=True)
def disks(program,work):
    # The programs of the tests, when they were built: deletion and updates of the map.
    actions=HERE/('test-actions.exe' if WINDOWS else 'test-actions')
    follow=HERE/('check-watch.exe' if WINDOWS else 'check-watch')
    failed=[]
    # One disk that fails does not hide the others.
    def attempt(check,*args):
        try:check(*args)
        except (AssertionError,OSError,subprocess.SubprocessError) as e:
            failed.append(args[-1]);print(f'{args[-1]}, {check.__name__}: FAILED, {e}',flush=True)
    with disk_images(work) as found:
        for name,root in found:
            expected=make_tree(root/'tree')
            attempt(scan,program,root/'tree',expected,name)
            attempt(whole,program,root,expected,name)
            if name in ('fat32','exfat') and actions.exists():attempt(deletion,actions,root,name)
            if follow.exists():attempt(updates,follow,root/'tree',expected['files'],name)
    assert not failed,'failed disks: '+', '.join(sorted(set(failed)))
def updates(follow,root,files,name):
    """The open map notices a new file and its deletion."""
    run=subprocess.Popen([str(follow),str(root),str(root)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True)
    try:
        assert run.stdout.readline().strip()=='ready',name
        def until(count):
            start=time.time()
            while True:
                run.stdin.write('300\n');run.stdin.flush()
                line=run.stdout.readline().split()
                assert line,(name,run.poll())
                if int(line[4])==count:return time.time()-start
                assert time.time()-start<15,f'{name}: {line[4]} files on the map, expected {count}'
        until(files)
        fresh=root/'empty'/'fresh.bin'
        fresh.write_bytes(b'x'*BLOCK);came=until(files+1)
        fresh.unlink();went=until(files)
        print(f'{name}, updates: OK, {came:.1f} and {went:.1f} s',flush=True)
    finally:
        run.stdin.close()
        try:run.wait(timeout=10)
        except subprocess.TimeoutExpired:run.kill();run.wait()

def install(program,work,verdict):
    """The installer of this repository takes this build from a local address."""
    env=dict(os.environ,DISKEYE_QUIET='1')
    if WINDOWS:
        shutil.copy(program,work/'DiskEye.exe')
        digest=hashlib.sha256(program.read_bytes()).hexdigest()
        if verdict=='refused':digest='0'*64
        (work/'SHA256SUMS').write_text(f'{digest}  DiskEye.exe\n')
        place=Path(os.environ['LOCALAPPDATA'])/'Programs'/'DiskEye'/'DiskEye.exe'
        script=(HERE.parent/'install-win.ps1').read_text(encoding='utf-8')
        # The PowerShell every Windows has, and the script as text: that is how the command from the README runs it.
        command=['powershell','-NoProfile','-ExecutionPolicy','Bypass','-Command','$input | Out-String | Invoke-Expression']
    else:
        archive=program.parent/('DiskEye-mac.zip' if program.parent.name!='intel' else 'DiskEye-mac-intel.zip')
        if not archive.exists():archive=HERE/archive.name
        shutil.copy(archive,work/archive.name)
        place=next((p for p in (Path.home()/'Applications'/'DiskEye.app',Path('/Applications/DiskEye.app')) if p.exists()),Path('/Applications/DiskEye.app'))
        script=(HERE.parent/'install-mac.sh').read_text(encoding='utf-8')
        command=['sh','-s']
    before=place.exists()
    handler=functools.partial(http.server.SimpleHTTPRequestHandler,directory=str(work))
    handler.func.log_message=lambda *a:None
    server=http.server.ThreadingHTTPServer(('127.0.0.1',0),handler)
    threading.Thread(target=server.serve_forever,daemon=True).start()
    env['DISKEYE_URL']=f'http://127.0.0.1:{server.server_address[1]}'+('' if WINDOWS else '/'+archive.name)
    run=subprocess.run(command,input=script.encode(),env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=120)
    server.shutdown()
    said=run.stdout.decode('utf-8','replace')
    if verdict=='refused':
        assert 'Nothing was installed' in said and place.exists()==before,said
        print('installer: OK, a build that is not from the release is refused',flush=True)
        return None
    assert run.returncode==0 and 'Installed' in said and place.exists(),said
    print(f'installer: OK, {place}',flush=True)
    return place
def version(program):
    if program.suffix=='.app':
        return plistlib.loads((program/'Contents'/'Info.plist').read_bytes())['CFBundleShortVersionString']
    api=ctypes.windll.version;name=str(program)
    data=ctypes.create_string_buffer(api.GetFileVersionInfoSizeW(name,None))
    assert api.GetFileVersionInfoW(name,0,len(data),data),'no version in the file'
    value=ctypes.c_void_p();size=ctypes.c_uint()
    api.VerQueryValueW(data,'\\',ctypes.byref(value),ctypes.byref(size))
    words=ctypes.cast(value,ctypes.POINTER(ctypes.c_uint32))
    return f'{words[2]>>16}.{words[2]&65535}.{words[3]>>16}'

def main():
    options=argparse.ArgumentParser(description=__doc__,formatter_class=argparse.RawDescriptionHelpFormatter)
    options.add_argument('program',type=Path)
    options.add_argument('--window',action='store_true')
    options.add_argument('--disks',action='store_true')
    options.add_argument('--install',choices=('accepted','refused'))
    asked=options.parse_args()
    program=asked.program.resolve()
    wanted=(HERE.parent/'VERSION').read_text().strip()
    assert version(program)==wanted,f'version {version(program)}, expected {wanted}'
    print('version: OK, '+wanted,flush=True)
    with tempfile.TemporaryDirectory(prefix='diskeye-smoke-') as name:
        # On a Mac the temporary folder is reached through a link.
        work=Path(name).resolve();tree=work/'tree'
        expected=make_tree(tree)
        # A second name adds a file to the count and nothing to the size.
        os.link(tree/'one.bin',tree/'empty'/'same.bin')
        both=dict(expected,files=expected['files']+1)
        scan(program,tree,both,'folder')
        if WINDOWS:scan(program,'\\\\localhost\\'+str(tree).replace(':','$',1),both,'network') if asked.disks else None
        if asked.window:window(program,tree,'window')
        if asked.window and WINDOWS:menus(program,work)
        if asked.disks:disks(program,work)
        if asked.install:
            place=install(program,work,asked.install)
            if place:
                assert version(place)==wanted,version(place)
                scan(place,tree,both,'installed program')
                if asked.window:window(place,tree,'its window')
    print('All smoke checks passed')
if __name__=='__main__':
    if hasattr(sys.stdout,'reconfigure'):sys.stdout.reconfigure(encoding='utf-8')
    main()
