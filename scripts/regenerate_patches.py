#!/usr/bin/env python3
"""Reproduce incremental patches from committed source; preserve approved 01..10.
For the next revision, freeze the last HEAD boundary and append a new pair,
then add the patch to reliability-test.yml. Run from a full-history checkout.
"""
from pathlib import Path
import subprocess
import os
os.chdir(Path(__file__).resolve().parents[1])
BASE = '080e7e1037a3e5d322adf462a57e1cfe57c4da1f'
START = 'e73e8aa1d1a01376b34ae36e6ccbf386fda3d783'
# NOTE: 2c2f9612... (11-window-recovery) is not present in any remote
# (verified via the GitHub API); regenerating 11-13 needs that commit from
# the maintainer's archive. The other boundary commits exist upstream.
SERIES = [
    ('2c2f9612f5fc585dd4d38088001080454ade1122', '11-window-recovery'),
    ('ce9b657710d48931d0ce1062f7a90f84287f24b4', '12-vulkan-gguf'),
    ('HEAD', '13-technical-refinement'),
]

def git(*args):
    return subprocess.check_output(('git', *args))

def sources(a,b):
    names = git('diff','--name-only',a,b).decode().splitlines()
    return sorted(n for n in names if Path(n).suffix.lower() in
        '.c .cpp .h .hlsl .hlsli .vcxproj .filters .rc .sln .props .cs .py .ps1 .psm1 .manifest .html'.split()
        and not n.startswith('.scratch/') and n not in ('Whisper/D3D/shaderNames.h','Whisper/D3D/shaderNames.cpp'))

for path in git('ls-tree','--name-only','-r',START,'patches').decode().splitlines():
    if path.endswith('.patch') and Path(path).read_bytes().replace(b'\r\n',b'\n') != git('show',START+':'+path).replace(b'\r\n',b'\n'):
        raise SystemExit('Historic patch modified: '+path)
prev=START
for end,name in SERIES:
    git('merge-base','--is-ancestor',prev,end)
    files=sources(prev,end)
    if not files: raise SystemExit('No source changes for '+name)
    data=git('diff','--no-ext-diff','--no-color','--no-renames','--full-index','--diff-algorithm=myers','--src-prefix=a/','--dst-prefix=b/',prev,end,'--',*files)
    Path('patches/'+name+'.patch').write_bytes(data)
    print(name,len(files),'files')
    prev=end
Path('patches/expected-files.txt').write_bytes(('\n'.join(sources(BASE,'HEAD'))+'\n').encode())
