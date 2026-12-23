from PIL import Image
def load(p):
    b=open(p,'rb').read(); i=b.index(b'ENDHDR\n')+7; h=dict(l.split(' ',1) for l in b[:i].decode().split('\n') if ' ' in l)
    return Image.frombytes('RGBA',(int(h['WIDTH']),int(h['HEIGHT'])),b[i:])
