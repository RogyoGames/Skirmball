"""Rebuild recorded 2D sprite poses from local, editable drawing ingredients."""
import gzip
import hashlib
import json
import math
from pathlib import Path
import subprocess
import tempfile
from functools import lru_cache

from PIL import Image
from .sprite_atlas import extruded
from .sprite_image import SpriteImage

RECIPE_VERSION = 1
RUNNER = Path(__file__).with_name("paint-frames.mjs")


def unpack(path):
    with gzip.open(path, 'rb') as stream:
        text = stream.read(48 * 1024 * 1024 + 1)
    if len(text) > 48 * 1024 * 1024:
        raise ValueError("Sprite drawing sequence exceeds source limit")
    return json.loads(text)


def dimensions(size):
    if len(size) != 2 or any(type(v) is not int or v < 1 or v > 4096 for v in size):
        raise ValueError("Invalid sprite canvas")
    return tuple(size)


def rectangle(values, size):
    x, y, w, h = values
    if not all(type(v) is int for v in values) or not (0 <= x < x+w <= size[0] and 0 <= y < y+h <= size[1]):
        raise ValueError("Sprite drawing rectangle is outside its source")
    return (x,y,x+w,y+h)


def rgba_file(path):
    with Image.open(path) as im:
        return im.convert('RGBA')


@lru_cache(maxsize=256)
def vector(file, revision, element, colours):
    image = SpriteImage(Path(file))
    if element:
        image = image.select(element)
    return image.rgba(dict(colours))


def rasterize(directory, frames, backend, images, layers=()):
    directory.mkdir()
    for i, image in enumerate(images):
        image.save(directory / ('i%d.png' % i))
    job = dict(frames=frames, backend=backend, textures=len(images), layers=layers)
    (directory/'scene.json').write_text(json.dumps(job,separators=(',',':'),allow_nan=False),encoding='utf-8')
    subprocess.run(['node',str(RUNNER),str(directory)],check=True,timeout=420,
                   stdout=subprocess.DEVNULL,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))


class CanvasFrame:
    def __init__(self, sheet, index):
        self.sheet = sheet
        self.index = index
        self.size = dimensions(sheet.frames[index]['size'])

    def rgba(self, palette=None):
        if palette:
            raise ValueError("Select the authored paint of a composed sprite")
        image = rgba_file(self.sheet.output() / ('%d.png' % self.index))
        expected = self.sheet.frames[self.index].get('rgbaSha256')
        if expected and hashlib.sha256(image.tobytes()).hexdigest() != expected:
            raise ValueError("Rebuilt sprite differs from reference: " + self.sheet.frames[self.index]['id'])
        return image


class CanvasSource:
    def __init__(self, path, source):
        data = unpack(path)
        if data['schema'] != RECIPE_VERSION or data['backend'] not in ('cpu','gpu','swiftshader'):
            raise ValueError("Unsupported sprite drawing format")
        self.source = source
        self.commands = data['commands']
        self.frames = data['frames']
        if not 1 <= len(self.frames) <= 512:
            raise ValueError("A sprite drawing sequence has 1 to 512 poses")
        self.ids = {frame['id']:i for i,frame in enumerate(self.frames)}
        if len(self.ids) != len(self.frames):
            raise ValueError("Duplicate pose in sprite sequence")
        self.backend = data['backend']
        self.resources = data['textures']
        self.tracks = data.get('tracks',{})
        self.temp = None
        self.ready = None
        for record in self.resources:
            for cell in record.get('cells',[]):
                if 'svg' in cell:
                    source.depend(cell['svg'])
            if record.get('type')=='file':
                source.depend(record['path'])

    def select(self,name):
        return CanvasFrame(self,self.ids[name])

    def output(self):
        if self.ready is not None:
            return self.ready
        self.temp = tempfile.TemporaryDirectory(prefix='bct-bank-poses-')
        work = Path(self.temp.name)
        images = self.materials(work)
        def resolve(frame):
            indices=frame['draw']
            if any(type(i) is not int or not 0 <= i < len(self.commands) for i in indices):
                raise ValueError("Unknown drawing command")
            return dict(size=dimensions(frame['size']),ops=[self.commands[i] for i in indices])
        result=work/'frames'
        layers = [dict(record,index=i) for i,record in enumerate(self.resources)
                  if record.get('live') and record['type'] in ('polar-light','paint')]
        rasterize(result,[resolve(frame) for frame in self.frames],self.backend,images,layers)
        self.ready=result
        return result

    def materials(self,work):
        images=[None] * len(self.resources)
        pending=set(range(len(images)))
        while pending:
            batch={}
            progressed=False
            for i in sorted(pending):
                entry=self.resources[i]
                dependencies=[c['texture'] for c in entry.get('cells',[]) if 'texture' in c]
                dependencies.extend(op[1] for op in entry.get('ops',[]) if op[0]=='drawImage')
                if any(type(k) is not int or not 0<=k<i for k in dependencies):
                    raise ValueError("Invalid ingredient dependency")
                if any(images[k] is None for k in dependencies):
                    continue
                if entry['type']=='paint':
                    batch.setdefault(entry.get('backend','cpu'),[]).append(i)
                else:
                    images[i]=self.material(entry,images)
                    pending.remove(i)
                progressed=True
            for backend, indices in batch.items():
                used=sorted({op[1] for i in indices for op in self.resources[i]['ops'] if op[0]=='drawImage'})
                local={old:new for new,old in enumerate(used)}
                def remap(op):
                    return ['drawImage',local[op[1]],*op[2:]] if op[0]=='drawImage' else op
                frames=[dict(size=dimensions(self.resources[i]['size']),ops=[remap(op) for op in self.resources[i]['ops']]) for i in indices]
                folder=work/('layer-%d' % indices[0])
                rasterize(folder,frames,backend,[images[k] for k in used])
                for j,i in enumerate(indices):
                    images[i]=rgba_file(folder/('%d.png' % j))
                    pending.remove(i)
            if not progressed:
                raise ValueError("Unresolved sprite ingredients")
        return images

    def material(self,entry,images):
            size=dimensions(entry['size']);kind=entry['type']
            if kind=='layout':
                image=Image.new('RGBA',size)
                for c in entry['cells']:
                    if 'svg' in c:
                        p=self.source.depend(c['svg'])
                        art=vector(str(p),self.source.inputs[c['svg']],c.get('element'),tuple(sorted(c.get('palette',{}).items())))
                    else:
                        art=images[c['texture']]
                    box=c.get('crop')
                    tile=art.crop(rectangle(box,art.size)) if box else art
                    if 'resize' in c:
                        tile=tile.resize(dimensions(c['resize']),Image.Resampling.LANCZOS)
                    if c.get('extrude'):
                        tile=extruded(tile,c['extrude'])
                    image.paste(tile,tuple(c['at']))
            elif kind=='file':
                image=rgba_file(self.source.depend(entry['path']))
            elif kind=='polar-light':
                image=self.polar_light(size,entry)
            elif kind=='pigment-deposit':
                from .pigment import deposit
                image=deposit(size,entry)
            else:
                raise ValueError("Unknown sprite ingredient")
            if image.size!=size:
                raise ValueError("Sprite ingredient dimensions changed")
            return image

    @staticmethod
    def polar_light(size,entry):
        # The edge, bleed and radial falloff are independent of pose or heading.
        def smooth(x):
            u=max(0,min(1,x))
            return u*u*(3-2*u)
        w,h=size;pixels=bytearray(w*h*4)
        for y in range(h):
            for x in range(w):
                dx,dy=(2*x+1)/w-1,(2*y+1)/h-1
                r=math.hypot(dx,dy)
                if r>=1:continue
                a=math.atan2(abs(dy),abs(dx));angular=1-smooth((a-entry['angle'])/entry['penumbra'])
                radial=1-smooth((r-entry['core'])/(1-entry['core']));spill=1-smooth(r/entry['spill'])
                alpha=entry['intensity']*angular*radial+entry['bleed']*spill*(1-angular)
                k=4*(w*y+x)
                pixels[k:k+4]=bytes([math.floor(v+g*radial+.5) for v,g in zip(entry['rgb'],entry['radialRGB'])]+[math.floor(255*alpha+.5)])
        return Image.frombytes('RGBA',size,bytes(pixels))
