"""Check the actual decoded export against the edit points, including AAC delay."""
import json
import subprocess as sp
import numpy as np
from scipy.signal import correlate,resample_poly
from build import HITS,CUTS,W,H,FPS,RATE,N,NAMES,take

def check(path):
    meta=json.loads(sp.check_output(['ffprobe','-v','error','-show_streams','-of','json',path]))
    video,sound=meta['streams'][:2]
    assert (video['width'],video['height'],video['pix_fmt'])==(W,H,'yuv420p')
    assert video['codec_name']=='h264' and sound['codec_name']=='aac'
    assert int(video['nb_frames'])==N and video['avg_frame_rate']==f'{FPS}/1'
    assert abs(float(video['duration'])-float(sound['duration']))<1/FPS
    cmd=['ffmpeg','-v','error','-xerror','-i',path]
    raw=sp.check_output(cmd+['-an','-vf','scale=90:160','-f','rawvideo','-pix_fmt','rgb24','-'])
    rgb=np.frombuffer(raw,np.uint8).reshape(N,160,90,3).astype(np.float32)
    chroma=np.mean(np.ptp(rgb,axis=-1),axis=(1,2))
    luma=rgb.mean(axis=(1,2,3))
    pcm=sp.check_output(cmd+['-vn','-ac','2','-ar',str(RATE),'-f','f32le','-'])
    stereo=np.frombuffer(pcm,'<f4').reshape(-1,2)
    src=take('strike')[int(.069*RATE):]
    for i,(hit,pitch) in enumerate(zip(HITS,[100,109,96,104,92,103,111,84])):
        ref=resample_poly(src,100,pitch,axis=0)[:int(.096*RATE)]
        p=hit*RATE//FPS
        margin=RATE//12
        clip=stereo[p-margin:p+margin+len(ref)]
        corr=sum(correlate(clip[:,j],ref[:,j],mode='valid') for j in range(2))
        err=(np.argmax(corr)-margin)/RATE
        print(f'{NAMES[i]}  {hit/FPS:.2f}s   audio {err*1000:+.1f} ms   chroma '
              f'{chroma[hit-1]:.1f} -> {chroma[hit]:.1f} -> {chroma[hit+30]:.1f}')
        assert abs(err)<.5/FPS
        assert chroma[hit-1]<3 and chroma[hit+30]>15
        assert luma[hit]>luma[hit-1]+1
    assert luma[-1]<2
    print('Passed',N,'frames,',N/FPS,'seconds')

if __name__=='__main__':
    check('Danzhou.mp4')
