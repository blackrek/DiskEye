# python compiler.py <folder>          the Rust compiler for this system
# python compiler.py <folder> intel    adds to it the library for Macs with an Intel processor
import concurrent.futures, hashlib, subprocess, os, sys, pathlib
os.makedirs(sys.argv[1],exist_ok=True)
os.chdir(sys.argv[1])
os.makedirs("parts",exist_ok=True)
os.chdir("parts")
windows=os.name=="nt"
intel=sys.argv[2:]==["intel"]
arch="x86_64-pc-windows-msvc" if windows else "x86_64-apple-darwin" if intel else "aarch64-apple-darwin"
def chunk(args):
    url,i,n=args
    if not windows:
        for _ in range(3):
            p=subprocess.run(["curl","-sfL","--max-time","60","-r",str(i)+"-"+str(i+n-1),url],stdout=subprocess.PIPE)
            if not p.returncode and len(p.stdout)==n:return p.stdout
        raise RuntimeError("Incomplete download")
    target=pathlib.Path(url.split('/')[-1]+str(i))
    for _ in range(10):
        if target.exists() and target.stat().st_size==n:return target
        subprocess.run(["curl.exe" if windows else "curl","-sfL","--max-time","150","-r",str(i)+"-"+str(i+n-1),url,"-o",str(target)])
    if target.exists() and target.stat().st_size==n:return target
    raise Exception(str(target))
for p,n,h in ([("rust-std",30370904,"c3e882195d02fc6af0444a67e2929431f041d867ca1018a853acb61052108c4c")] if intel and not windows else [("rustc",77822808,"89d7f3846c892f5c025dfbb8b9a0291895cf51c80441b9e9e4a1139b7218ea6c"),("rust-std",23408020,"d0c5ef973943cc926f5d57716ffbaec82f94f30557da4607a668ba9b09b922a6")] if windows else [("rustc",51397900,"48a4996564c1abca4cc127fb6c4a074fa3f30a5a4e28541352410507dd994201"),("rust-std",30476744,"8095a1b29a4ea8cc9233515a47aacc7708c2ff79a5b9b914242ce4dff1627b84")]):
    url="https://static.rust-lang.org/dist/2026-11-27/"+p+"-1.100.1-"+arch+".tar.xz"
    out=pathlib.Path(p+'.tar.xz')
    if out.exists() and hashlib.sha256(out.read_bytes()).hexdigest()==h:
        subprocess.run(["tar","-xf",str(out),"--strip-components","2"],check=True)
        continue
    size=524288
    with concurrent.futures.ThreadPoolExecutor(7) as ex:
        if not windows:
            # Temporary Mac builds: verify before extracting, no archive or chunk files.
            data=b"".join(ex.map(chunk,[(url,i,min(size,n-i)) for i in range(0,n,size)]))
            if hashlib.sha256(data).hexdigest()!=h:raise ValueError(p)
            subprocess.run(["tar","-xf","-","--strip-components","2"],input=data,check=True)
            del data
            print(p,"ok",flush=True)
            continue
        out=pathlib.Path(p+'.tar.xz')
        with out.open("wb") as f:
            for part in ex.map(chunk,[(url,i,min(size,n-i)) for i in range(0,n,size)]):f.write(part.read_bytes())
        if hashlib.sha256(out.read_bytes()).hexdigest()!=h:raise ValueError(p)
        subprocess.run(["tar","-xf",str(out),"--strip-components","2"],check=True)
        for part in pathlib.Path(".").glob(url.split("/")[-1]+"[0-9]*"):part.unlink()
        print(p,"ok",flush=True)
subprocess.run(["bin/rustc.exe" if windows else "bin/rustc","-Vv"],check=True)
