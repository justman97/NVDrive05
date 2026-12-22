"""Loopable band-limited road Foley. No external sound library."""
import numpy as np
from pathlib import Path
import wave
root=Path(__file__).resolve().parents[1]/'Import'
rng=np.random.default_rng(863)
sr=32000
def save(name,signal,rms=.108,once=False):
    a=signal-signal.mean()
    a=np.tanh(a*(rms/(a.std()+1.e-8)))
    if not once:
        # remove any sample discontinuity over a 30ms loop seam
        n=960
        mix=.5-.5*np.cos(np.linspace(0,np.pi,n))
        a[:n]=mix*a[:n]+(1.-mix)*a[-n:]
        a=a[:-n]
    with wave.open(str(root/(name+'.wav')),'wb') as w:
        w.setparams((1,2,sr,0,'NONE','NONE'));w.writeframes((a*32760).astype('<i2').tobytes())
t=np.arange(sr*6)/sr
freq=np.fft.rfftfreq(len(t),1/sr)
def noise(low,high):
    scale=1./np.sqrt(1+(low/np.maximum(.05,freq))**6)/np.sqrt(1+(freq/high)**8)
    a=np.fft.irfft(np.fft.rfft(rng.standard_normal(len(t)))*scale)
    return a/a.std()
def tone(x):return np.sin(np.cumsum(x)*(2*np.pi/sr))
save('Roll',noise(54,245)+.48*noise(320,1100)+.16*noise(970,4250)+.15*tone(102+noise(.6,3)))
grit=np.maximum(noise(3,76)-.27,0)**1.85
save('Slush',.72*noise(85,570)+(.32+.45*grit)*noise(630,5500)+.18*noise(3100,7300))
save('Wind',noise(64,370)*(.87+.11*noise(.33,1.66))+.42*noise(230,2600))
save('Brake',.66*noise(90,500)+.11*tone(1730+noise(4,23)*6)+.34*noise(980,7100))
save('Slip',noise(140,920)+.69*noise(880,3450)+.65*tone(680+noise(2,7)*41)+.29*tone(1080+noise(4,19)*80))
save('Town',.82*noise(55,210)+.41*noise(360,2500)+.11*tone(132+noise(.3,.8)*7)*np.exp(-((t-3.1)/.92)**2))
pulse=np.maximum(t-.059,0)
a=(noise(41,294)+.33*noise(310,1300))*np.exp(-t*38)+.46*(noise(55,147)+.19*noise(400,2200))*(pulse>0)*np.exp(-pulse*23)
save('Shift',(a*(1-np.exp(-700*t)))[:9600],.139,True)
