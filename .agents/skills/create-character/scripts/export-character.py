"""Read a saved native Illustrator character into the common sprite source format."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import sys
import tempfile
import win32com.client

ROOT = Path(__file__).resolve().parents[4]
sys.path.insert(0, str(ROOT / 'temporary-tool'))
sys.path.insert(0, str(ROOT / 'assets-bank/tools'))
from temporary_spaces import TemporarySpaces
from production.source_compaction import compact_source

TYPES = {'box': 'carry-two-hand', 'pistol': 'weapon-one-hand', 'rifle': 'weapon-two-hand'}
CLIPS = {'box_idle': ('carry-idle', 'Porter · repos'), 'box_walk': ('carry-walk', 'Porter · marche'),
         'pistol_idle': ('aim-one-idle', 'Arme à une main · repos'), 'pistol_walk': ('aim-one-walk', 'Arme à une main · marche'),
         'pistol_shoot': ('fire-one', 'Arme à une main · tir'), 'rifle_idle': ('aim-two-idle', 'Arme à deux mains · repos'),
         'rifle_walk': ('aim-two-walk', 'Arme à deux mains · marche'), 'rifle_shoot': ('fire-two', 'Arme à deux mains · tir'),
         'idle': ('idle', 'Repos'), 'walk': ('walk', 'Marche'), 'run': ('run', 'Course'), 'attack': ('attack', 'Attaque'), 'dead': ('dead', 'Au sol')}


def digest(path): return hashlib.sha256(path.read_bytes()).hexdigest()
def number(value): return f'{value:.5f}'.rstrip('0').rstrip('.') or '0'
def xy(point): return ' '.join(map(number, point))
def color(value): return '#' + ''.join(f'{round(c):02x}' for c in value) if value else 'none'


def markup(item):
    if item['type'] == 'GroupItem':
        return '<g opacity="'+number(item['opacity'])+'">'+''.join(markup(c) for c in item['children'])+'</g>'
    points=item['points']
    if not points: raise ValueError('Empty native path')
    path='M'+xy(points[0]['a'])
    for index in range(1,len(points)+(1 if item['closed'] else 0)):
        a=points[(index-1)%len(points)]; b=points[index%len(points)]
        path+=' C'+xy(a['r'])+' '+xy(b['l'])+' '+xy(b['a'])
    if item['closed']: path+=' Z'
    join='round' if 'ROUND' in item['join'] else 'bevel' if 'BEVEL' in item['join'] else 'miter'
    cap='round' if 'ROUND' in item['cap'] else 'square' if 'PROJECT' in item['cap'] else 'butt'
    return f'<path d="{path}" fill="{color(item["fill"])}" stroke="{color(item["stroke"])}" stroke-width="{number(item["width"])}" stroke-linejoin="{join}" stroke-linecap="{cap}" stroke-miterlimit="{number(item["miter"])}" opacity="{number(item["opacity"])}"/>'


def svg(board):
    width=round(board['width']);height=round(board['height'])
    return f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="0 0 {number(board["width"])} {number(board["height"])}">'+markup(board['drawing'])+'</svg>'


def write(path, body):
    path.parent.mkdir(parents=True,exist_ok=True)
    path.write_text(json.dumps(body,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')


def export(args):
    import re
    if not re.fullmatch(r'characters/[a-z0-9]+(?:-[a-z0-9]+)*',args.asset):raise ValueError('Character asset id required')
    space,_=TemporarySpaces().read(args.space_id,active_only=True)
    target=space/('work/character-export/staging' if args.staging else 'sources')/args.asset
    if target.exists():raise ValueError('Source exists; preserve and revise it explicitly instead of overwriting')
    if args.accessories and any((space/'sources/props'/(name+'-01')).exists() for name in TYPES):
        raise ValueError('Reference accessories already exist; export the character without --accessories')
    source=Path(args.ai).resolve(strict=True); original=digest(source)
    work=space/'work/character-export';work.mkdir(parents=True,exist_ok=True)
    descriptor,temporary=tempfile.mkstemp(suffix='.json',dir=work)
    import os
    os.close(descriptor);temporary=Path(temporary)
    try:
        app=win32com.client.GetActiveObject('Illustrator.Application.29')
        script=(Path(__file__).parent/'capture-illustrator.jsx').read_text(encoding='utf-8')
        result=json.loads(app.DoJavaScript('var request='+json.dumps({'source':source.as_posix(),'output':temporary.as_posix(),'geometry':not args.pdf_vectors})+';'+script))
        if not result.get('ok') or not result.get('saved'):raise ValueError(str(result))
        if digest(source)!=original:raise ValueError('Native source changed during capture')
        boards=json.loads(temporary.read_text(encoding='utf-8-sig'))['boards']
    finally:temporary.unlink(missing_ok=True)
    pdf=None
    if args.pdf_vectors:
        if args.pymupdf_root:sys.path.insert(0,str(Path(args.pymupdf_root).resolve(strict=True)))
        import pymupdf
        if pymupdf.VersionBind!='1.28.2':raise ValueError('PDF vector export requires PyMuPDF 1.28.2')
        pdf=pymupdf.open(source)
        if len(pdf)!=len(boards):raise ValueError('PDF-compatible AI must contain every artboard')
    frames=[];clips={};images={};props=[];payloads={}
    for board_index,board in enumerate(boards):
        if pdf and (abs(pdf[board_index].rect.width-board['width'])>.01 or abs(pdf[board_index].rect.height-board['height'])>.01):
            raise ValueError('Saved PDF page scale differs from its native artboard')
        drawing_svg=pdf[board_index].get_svg_image() if pdf else svg(board)
        board['exportSvg']=drawing_svg
        note=json.loads(board['note'])
        if note.get('kind')=='accessory':props.append((board,note));continue
        frame_id=board['id'].replace('_','-');filename='frames/'+frame_id+'.svg'
        width=board['width'];height=board['height'];anchor=note['anchor']
        frame={'id':frame_id,'image':filename,'pivot':[anchor[0]/width,anchor[1]/height]}
        held=note.get('attachment')
        if held:
            frame['socket']={'type':held.get('type') or TYPES[held['asset']],
                'position':[held['position'][0]/width,held['position'][1]/height],
                'rotation':held.get('rotation',0),'layer':'above'}
        frames.append(frame);payloads[filename]=drawing_svg.encode('utf-8')
        images[filename]={'sha256':hashlib.sha256(payloads[filename]).hexdigest(),'artboard':board['id']}
        row=note['animation'];clip_id,title=CLIPS.get(row,(row.replace('_','-'),row.replace('_',' ')))
        mode=note.get('mode') or ('hold' if row=='dead' else 'loop' if note['loop'] else 'once')
        clip=clips.setdefault(clip_id,{'id':clip_id,'name':title,'mode':mode,'steps':[]})
        step={'frame':frame_id}
        if mode!='hold':step['duration']=note['duration']
        clip['steps'].append(step)
    body={'schema':1,'id':args.asset,'name':args.name,'kind':'sprite','pixelsPerUnit':args.pixels_per_unit,
        'frames':frames,'animations':list(clips.values())}
    expanded=Path(tempfile.mkdtemp(prefix='expanded-',dir=work))
    for name,data in payloads.items():
        path=expanded/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(data)
    write(expanded/'asset.json',body)
    compact=compact_source(expanded,target,visual=not args.exact)
    if digest(source)!=original:raise ValueError('Native study changed during export')
    write(work/(args.asset.split('/')[-1]+'-export.json'),{
        'study':str(source),'masterHash':original,'images':images,'source':str(target),'compaction':compact})
    if expanded.resolve().parent!=work.resolve():raise ValueError('Expanded export escaped owned work')
    shutil.rmtree(expanded)
    emitted=[]
    if args.accessories:
        for board,note in props:
            name=note['asset'];prop=space/'sources/props'/(name+'-01')
            if prop.exists():raise ValueError('Accessory source already exists: '+str(prop))
            prop.mkdir(parents=True);(prop/'top.svg').write_text(board['exportSvg'],encoding='utf-8')
            anchor=note['anchor'];width=board['width'];height=board['height']
            attachment={'type':TYPES[name],'frame':'top'}
            if note.get('muzzle'):attachment['points']={'muzzle':[note['muzzle'][0]/width,note['muzzle'][1]/height]}
            write(prop/'asset.json',{'schema':1,'id':'props/'+name+'-01','name':{'box':'Carton 1','pistol':'Pistolet 1','rifle':'Fusil 1'}[name],
                'kind':'sprite','pixelsPerUnit':args.pixels_per_unit,'attachment':attachment,
                'frames':[{'id':'top','image':'top.svg','pivot':[anchor[0]/width,anchor[1]/height]}]})
            emitted.append('props/'+name+'-01')
    print(json.dumps({'ok':True,'asset':args.asset,'frames':len(frames),'animations':len(clips),'accessories':emitted,
        'masterHash':original,'sourceBytes':compact['afterBytes'],'verifiedFrames':compact['verifiedFrames']}))


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--ai',required=True);parser.add_argument('--asset',required=True);parser.add_argument('--name',required=True)
    parser.add_argument('--space-id',required=True);parser.add_argument('--pixels-per-unit',type=float,default=160)
    parser.add_argument('--accessories',action='store_true')
    parser.add_argument('--staging',action='store_true',help='Prepare a revision in the owned work area without replacing current source')
    parser.add_argument('--exact',action='store_true',help='Retain exact pixels instead of measured visual geometry optimization')
    parser.add_argument('--pdf-vectors',action='store_true',help='Export native PDF-compatible AI artboards as editable SVG; metadata still comes from Illustrator')
    parser.add_argument('--pymupdf-root',help='Explicit installed PyMuPDF 1.28.2 package directory when not on the Python path')
    export(parser.parse_args())
