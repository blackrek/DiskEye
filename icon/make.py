"""Render the drawings with headless Edge and pack DiskEye.ico and DiskEye.icns."""
import struct,subprocess,tempfile,time,zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from draw import DRAWINGS,drawing

EDGE=Path('C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe')
here=Path(__file__).parent

def render(size,box,folder):
    folder=folder/f'{size}-{box[0]}'
    folder.mkdir()
    """PNG with a transparent background. `box` is the visible part of the 1024 grid."""
    image=DRAWINGS[drawing(size)].replace('viewBox="0 0 1024 1024"',f'viewBox="{box}" width="{size}" height="{size}"')
    page=folder/'icon.html'
    page.write_text(f'<!doctype html><style>body{{margin:0;overflow:hidden}}svg{{display:block}}</style>{image}',encoding='utf-8')
    out=folder/f'{size}.png'
    out.unlink(missing_ok=True)
    # The window has a minimum size, so a large one is rendered and cut to the icon.
    side=max(size,512)
    subprocess.run([EDGE,'--headless=new','--disable-gpu','--hide-scrollbars','--force-device-scale-factor=1',
        '--default-background-color=00000000',f'--user-data-dir={folder/"profile"}',
        f'--window-size={side},{side}',f'--screenshot={out}',page.as_uri()],check=True,capture_output=True,timeout=60)
    # The launcher returns before the browser has written the file.
    end=time.monotonic()+30
    while not out.exists() or not out.read_bytes().endswith(b'IEND\xaeB`\x82'):
        if time.monotonic()>end:raise TimeoutError(out)
        time.sleep(.05)
    return out.read_bytes()

def pixels(png,size):
    """RGBA rows of the top left square of an 8-bit PNG."""
    w,h,depth,kind,_,_,lace=struct.unpack('>IIBBBBB',png[16:29])
    assert (depth,kind,lace)==(8,6,0) and w>=size and h>=size
    at,data=8,b''
    while at<len(png):
        n=struct.unpack('>I',png[at:at+4])[0]
        if png[at+4:at+8]==b'IDAT':data+=png[at+8:at+8+n]
        at+=n+12
    raw,stride=zlib.decompress(data),w*4
    last,rows=bytearray(stride),[]
    for y in range(size):
        f=raw[y*(stride+1)]
        row=bytearray(raw[y*(stride+1)+1:(y+1)*(stride+1)])
        for i in range(stride):
            a=row[i-4] if i>3 else 0
            b=last[i]
            c=last[i-4] if i>3 else 0
            if f==1:add=a
            elif f==2:add=b
            elif f==3:add=(a+b)//2
            elif f==4:
                p=a+b-c
                add=min((abs(p-a),0,a),(abs(p-b),1,b),(abs(p-c),2,c))[2]
            else:add=0
            row[i]=(row[i]+add)&255
        rows.append(bytes(row[:size*4]))
        last=row
    return rows

def pack(rows):
    size=len(rows)
    chunk=lambda t,d:struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
    return b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',size,size,8,6,0,0,0))+chunk(b'IDAT',zlib.compress(b''.join(b'\0'+row for row in rows),9))+chunk(b'IEND',b'')

def argb(rows):
    """The 16 and 32 px slots of icns hold planes A, R, G, B as runs of up to 128 bytes, not PNG."""
    data,out=b''.join(rows),b'ARGB'
    for channel in (3,0,1,2):
        plane=data[channel::4]
        for i in range(0,len(plane),128):
            part=plane[i:i+128]
            out+=bytes([len(part)-1])+part
    return out

with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
    tmp=Path(tmp).resolve()
    # Windows icons use the whole square, macOS ones keep the margin of the grid.
    with ThreadPoolExecutor(4) as pool:
        def draw(box,sizes):return {s:pool.submit(lambda s:pixels(render(s,box,tmp),s),s) for s in sizes}
        win=draw('92 92 840 840',(16,20,24,32,40,48,64,128,256))
        mac=draw('0 0 1024 1024',(16,32,64,128,256,512,1024))
        win={s:f.result() for s,f in win.items()}
        mac={s:f.result() for s,f in mac.items()}

at=6+16*len(win)
head,body=struct.pack('<HHH',0,1,len(win)),b''
for s,png in ((s,pack(rows)) for s,rows in win.items()):
    head+=struct.pack('<BBBBHHII',s%256,s%256,0,0,1,32,len(png),at+len(body))
    body+=png
(here/'DiskEye.ico').write_bytes(head+body)

png={s:pack(rows) for s,rows in mac.items()}
items=b''.join(kind+struct.pack('>I',len(data)+8)+data for kind,data in (
    (b'ic04',argb(mac[16])),(b'ic05',argb(mac[32])),(b'ic07',png[128]),(b'ic08',png[256]),(b'ic09',png[512]),
    (b'ic10',png[1024]),(b'ic11',png[32]),(b'ic12',png[64]),(b'ic13',png[256]),(b'ic14',png[512])))
(here/'DiskEye.icns').write_bytes(b'icns'+struct.pack('>I',len(items)+8)+items)
(here/'preview.png').write_bytes(png[256])
print('ico',(here/'DiskEye.ico').stat().st_size,'icns',(here/'DiskEye.icns').stat().st_size)
