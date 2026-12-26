"""Render the 9:16 Danzhou cut. Run with Python 3.10+ and FFmpeg."""
import os
import subprocess as sp
from pathlib import Path
from tempfile import TemporaryDirectory
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.io import wavfile
from scipy.signal import resample_poly, butter, sosfilt

ROOT = Path(__file__).resolve().parent
os.chdir(ROOT)
W,H,FPS,RATE=1080,1920,25,48000
SIZE=f'{W}x{H}'
N=558
# Actual note onsets on the original take. All drum attacks are locked to frames.
HITS=[round((t-1.96)*FPS) for t in (2.73,5.99,8.26,10.46,12.76,15.02,17.31,19.49)]
CUTS=[0]+[h-9 for h in HITS[1:]]+[N]
NAMES=['梅坚强','东坡书院','松涛水库','白马井渔港','洋浦千年古盐田','洋浦大桥','海花岛','龙门激浪']
FONTS=Path(os.getenv('CJK_FONTS','/usr/share/fonts/opentype/noto'))

def take(name):
    rate,data=wavfile.read('assets/'+name+'.wav')
    assert rate==RATE and data.shape[1]==2 and data.dtype==np.int16
    return data.astype(np.float64)/32768

def mix(path):
    n=N*RATE//FPS
    time=np.arange(n)/RATE
    start=round(1.96*RATE)
    score=take('score')[start:start+n]
    sea=take('sea')
    # Bring in the tide before the flute and let it outlast the music.
    out=score*.94
    out[:RATE*3]+=sea[2*RATE:5*RATE]*np.linspace(6,0,RATE*3)[:,None]
    tail=sea[-RATE*8:]*np.interp(time[:RATE*8],[0,2.7,4.6,6.6,8],[0,1,5,6,1])[:,None]
    out[-len(tail):]+=tail
    hit=take('strike')[round(.069*RATE):]
    hit+=1.5*sosfilt(butter(2,900,fs=RATE,btype="high",output="sos"),hit,axis=0)
    for frame,pitch,gain in zip(HITS,[100,109,96,104,92,103,111,84],
                                [1.22,1.03,1.1,1.12,1.15,1.16,1.17,1.42]):
        drum=resample_poly(hit,100,pitch,axis=0)
        k=frame*RATE//FPS
        size=min(n-k,len(drum))
        out*=np.interp(time-frame/FPS,[-.08,0,.09,.36],[1,.55,.62,1])[:,None]
        out[k:k+size]+=drum[:size]*gain*1.28
    out*=np.interp(time,[0,.16,time[-1]-.85,time[-1]],[0,1,1,0])[:,None]
    out=.94*np.tanh(1.52*out)
    wavfile.write(path,RATE,np.rint(out*32767).astype(np.int16))

def typography(index,final=False):
    """Transparent title plate in output coordinates, separate from camera motion."""
    card=Image.new('RGBA',(W,H))
    d=ImageDraw.Draw(card)
    ivory=(255,247,223,255)
    gold=(255,217,145,255)
    def font(size,bold=True):
        return ImageFont.truetype(str(FONTS/('NotoSerifCJK-'+('Bold' if bold else 'Regular')+'.ttc')),size,index=2)
    def label(x,y,s,size,tracking=0,ink=ivory,bold=True):
        f=font(size,bold)
        for c in s:
            l,t,r,b=f.getbbox(c)
            d.text((x-(l+r)/2,y-(t+b)/2),c,fill=ink,font=f)
            x+=size+tracking
    def seal(x,y):
        d.rounded_rectangle((x-34,y-34,x+34,y+34),radius=8,fill='#b63321')
        d.rounded_rectangle((x-31,y-31,x+31,y+31),radius=6,outline='#f9d7a8',width=1)
        for k,c in enumerate('中点国亮'):
            label(x-14+k%2*28,y-14+k//2*28,c,26)
    if final:
        label(427,423,'儋州',197,29)
        seal(804,375)
        label(497,235,'海南',46,40,gold)
        for x in [355,626]:
            d.line((x,235,x+99,235),gold,width=2)
        f=ImageFont.truetype(str(FONTS/'NotoSerifCJK-Regular.ttc'),28)
        d.text((540,587),'D A N Z H O U',anchor='mm',fill=ivory,font=f)
    else:
        seal(136,1506)
        label(239,1506,NAMES[index],72,10)
        for k in range(8):
            x=104+35*k
            d.rectangle((x,1417,x+24,1421),gold if k==index else (255,250,235,110))
    return card.tobytes()

def render(tmp):
    binary=tmp/'expose'
    sp.run(['g++','-Wall','-O3','-std=c++17','-ffast-math','-fopenmp','expose.cpp','-o',str(binary)],check=True)
    mix(tmp/'mix.wav')
    (tmp/'title').write_bytes(typography(7,True))
    command=['ffmpeg','-v','error','-y','-f','rawvideo','-s',SIZE,'-pix_fmt','rgb24',
             '-framerate',str(FPS),'-i','-','-i',str(tmp/'mix.wav'),
             '-vf','scale=out_color_matrix=bt709:out_range=tv,format=yuv420p',
             '-color_primaries','bt709','-colorspace','bt709','-color_trc','bt709',
             '-c:v','libx264','-threads','4','-preset','veryfast','-crf','16','-g','50',
             '-c:a','aac','-b:a','256k','-movflags','+faststart','Danzhou.mp4']
    with sp.Popen(command,stdin=sp.PIPE) as mux:
        for i,h in enumerate(HITS):
            print(NAMES[i], CUTS[i], h, flush=True)
            (tmp/'caption').write_bytes(typography(i))
            sp.run(['ffmpeg','-v','error','-y','-i',f'assets/{i+1}.png','-vf',
                    f'scale={W}:{H}:force_original_aspect_ratio=increase:flags=lanczos,crop={W}:{H}',
                    '-pix_fmt','rgb24','-f','rawvideo',str(tmp/'rgb')],check=True)
            sp.run([str(binary),str(i),str(CUTS[i+1]-CUTS[i]),str(h-CUTS[i])],cwd=tmp,
                   stdout=mux.stdin,check=True)
        mux.stdin.close()
        if mux.wait(): raise RuntimeError('FFmpeg encoding failed')

if __name__=='__main__':
    with TemporaryDirectory() as directory:
        render(Path(directory))
