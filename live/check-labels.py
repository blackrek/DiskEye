"""A small directory tree, no traversal outside the fixture.

With a new folder as the argument the tree is made there and removed afterwards.
The pictures show the path of the tree, so the ones for the description are made in a folder with a neutral name."""
from contextlib import contextmanager
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import shutil
import sys
from measure import run

@contextmanager
def place():
    if len(sys.argv)>1:
        folder=Path(sys.argv[1])
        folder.mkdir(parents=True)
        try:yield folder
        finally:shutil.rmtree(folder)
    else:
        with TemporaryDirectory(prefix='map-') as tmp:yield tmp

with place() as tmp:
    root=Path(tmp)/'Disk'
    for rel,blocks in [
        ('Users/Alex/Documents/Projects',38),
        ('Users/Alex/Photos/Summer',15),
        ('Users/Alex/Downloads',8),
        ('Users/Public',4),
        ('Programs/Editor',12),
        ('Music/Albums',8),
        ('Video/Home',9),
        ('A very long name of a folder with spaces/Papers',5),
        ('Odds',1)
    ]:
        folder=root/rel
        folder.mkdir(parents=True)
        (folder/'sample.bin').write_bytes(b'a'*4096*blocks)
    (root/'pagefile.sys').write_bytes(b'a'*4096*24)
    info=run([str(root.resolve())],'labels')
    assert info['files']==10 and info['logical']==507904 and info['issues']==0
    print('fixture',info['folders'],info['files'],info['bytes'])
    for panel in ['footer','hover','history','home','volume','path','access','retry']:
        os.environ['DISK_STUDY_PANEL']=panel
        run([str(root.resolve())],panel)
        print(panel,'OK')
    for i in range(108):
        (root/f'item-{i:03d}').touch()
    os.environ['DISK_STUDY_PANEL']='scroll'
    run([str(root.resolve())],'scroll')
    print('scroll OK')
