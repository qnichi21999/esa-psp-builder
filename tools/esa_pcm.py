"""Repack the embedded Vorbis bank as seekable stereo/mono PCM for PSP."""
import struct,subprocess,sys,shutil
from pathlib import Path
from build_chowdren_psp import inspect_assets
def prepare(src,dest):
    counts=inspect_assets(src.resolve())
    n=counts[0];k=sum(counts)
    with (src/'Assets.dat').open('rb') as f,dest.open('xb') as g:
        g.write(f.read(2*n))
        offset=struct.unpack('<%dI'%k,f.read(4*k))+(f.seek(0,2),)
        g.seek(offset[0]);positions=[]
        for i in range(k):
            positions.append(g.tell());f.seek(offset[i]);b=f.read(offset[i+1]-offset[i])
            if n<=i<n+counts[1] and b[:4]==b'\x02\0\0\0':
                data=b[8:]
                assert data[:4]==b'OggS'
                ch=data[data.index(b'\x01vorbis')+11]
                assert ch in (1,2)
                rate=22050
                raw=subprocess.check_output(['ffmpeg','-loglevel','error','-i','pipe:0','-ar',str(rate),'-f','s16le','pipe:1'],input=data)
                assert raw and len(raw)%(2*ch)==0
                wav=struct.pack('<4sI4s4sIHHIIHH4sI',b'RIFF',36+len(raw),b'WAVE',b'fmt ',16,1,ch,rate,rate*2*ch,2*ch,16,b'data',len(raw))+raw
                b=struct.pack('<II',1,len(wav))+wav
            g.write(b)
        g.seek(2*n);g.write(struct.pack('<%dI'%k,*positions))
if __name__=='__main__':prepare(Path(sys.argv[1]),Path(sys.argv[2]))
