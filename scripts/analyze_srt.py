"""Usage: python scripts/analyze_srt.py first.srt second.srt
Reports candidate cue loops; only decoder logs can establish actual seek offsets.
"""
from pathlib import Path
import re,sys,unicodedata
from difflib import SequenceMatcher

def analyze(path):
    text=Path(path).read_text(encoding='utf-8-sig')
    cues=[]
    for block in re.split(r'\n[ \t]*\n',text):
        m=re.search(r'(\d+:\d+:\d+[,.]\d+)\s*-->\s*(\d+:\d+:\d+[,.]\d+).*\n([\s\S]+)',block)
        if m:
            t=unicodedata.normalize('NFKC',m[3]).translate(str.maketrans('يك','یک'))
            cues.append((m[1],m[2],' '.join(t.replace('\u200c',' ').casefold().split())))
    print(path,len(cues),'cues')
    i=0
    while i<len(cues):
        for size in range(1, min(12,(len(cues)-i)//3)+1):
            j=i+size
            while j<len(cues) and SequenceMatcher(None,cues[i+(j-i)%size][2],cues[j][2],autojunk=False).ratio()>=.90: j+=1
            if j-i>=size*3:
                print(cues[i][0], 'to',cues[j-1][1],(j-i)//size,'cycles;',j-i,'cues; preceding:',cues[i-1][2] if i else '-', 'pattern:',[c[2] for c in cues[i:i+size]])
                i=j
                break
        else: i+=1
if __name__=='__main__':
    for name in sys.argv[1:]: analyze(name)
