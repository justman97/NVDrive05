"""Approximate the NVDrive audio mix offline using the replay's RPM, load and spray."""
from pathlib import Path
import wave,sys
import numpy as np
from scipy.signal import butter,sosfilt
frames=[]
with open(sys.argv[1],'rb') as f:
    for _ in range(240):
        info=np.frombuffer(f.read(38*8),'<f8')
        f.seek(int(info[0])*4,1)
        frames.append(info)
fs=48000
def clip(name):
    with wave.open(str(Path('Import')/(name+'.wav')),'rb') as w:
        assert w.getnchannels()==1 and w.getsampwidth()==2
        return np.frombuffer(w.readframes(w.getnframes()),'<i2').astype(float)/32768,w.getframerate()
def loop(name,rate):
    data,sr=clip(name)
    idx=(np.cumsum(rate)*sr/fs)%len(data)
    return np.interp(idx,np.arange(len(data)+1),np.r_[data,data[0]])
def run(seq,seat):
    n=fs*5
    def signal(index):
        return np.interp(np.arange(n)*24/fs,np.arange(len(seq)),seq[:,index])
    speed,rpm,load,spray,slide=[signal(i) for i in [28,29,30,31,32]]
    vel=np.minimum(speed/104.,1.)
    rpmGrid=[800.,1333.333,2000.,3000.,4000.,5333.333]
    sound=np.zeros(n)
    for i,base in enumerate(rpmGrid):
        weights=np.interp(rpm,rpmGrid,np.eye(6)[i])
        for j in [0,1]:
            gain=np.sqrt(weights*(load if j else 1.-load))
            sound+=loop('V8_'+str(2*i+j),np.clip(rpm/base,.55,1.9))*gain*(.36 if seat else .63)
    cover=np.clip((-signal(2)-428.6)/2.75,0.,1.)
    roll=np.sqrt(vel)
    gains={'Roll':.41*roll*(1.-cover*.74),'Slush':.4*roll*cover+.32*spray,
           'Slip':.46*slide*(1.-.41*cover),'Town':np.full(n,.115),'Wind':.42*vel**2}
    for key,gain in gains.items():
        rate=.73+.66*vel
        if key=='Slush':rate+=.17*spray
        if key=='Slip':rate-=.23*cover
        if key=='Town':rate=np.ones(n)
        sound+=loop(key,rate)*gain*(.46 if seat else .90)
    for i in np.flatnonzero(np.diff(seq[:,33]))+1:
        tick,sr=clip('Shift')
        tick=np.interp(np.arange(0,len(tick),sr/fs),np.arange(len(tick)),tick)
        k=int(i*fs/24)
        sound[k:k+len(tick)]+=tick[:n-k]*.39*(.46 if seat else .9)
    if seat:sound=sosfilt(butter(2,1460,fs=fs,output='sos'),sound)
    ramp=np.linspace(0,1,2400)
    sound[:len(ramp)]*=ramp;sound[-len(ramp):]*=ramp[::-1]
    return sound
a=np.r_[run(np.array(frames[:120]),False),run(np.array(frames[120:]),True)]
print('peak / rms',abs(a).max(),a.std())
with wave.open(sys.argv[2],'wb') as f:
    f.setparams((1,2,fs,len(a),'NONE','not compressed'))
    f.writeframes((a*(26214./abs(a).max())).astype('<i2').tobytes())
