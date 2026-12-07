"""Reduce exported SVG structure while bounding shared path control-point error.

Only the measured path/group/local-use profile is optimized. General SVG shapes
remain supported by the ordinary exact compactor, not guessed by this optimizer.
"""
from collections import Counter
from copy import deepcopy
from xml.etree import ElementTree as ET
import math
import re
from .vector_geometry import DEFAULT, IDENTITY, NUMBER, clean, compact_numbers, inverse, matrix_text, num, parse, path_text, point, product, transform

TAG='{http://www.w3.org/2000/svg}'
ET.register_namespace('',TAG[1:-1])

def flat(image):
    if image.vector is None:raise ValueError('Visual optimization requires SVG paths')
    view=list(map(float,re.findall(NUMBER,image.vector.get('viewBox',f'0 0 {image.size[0]} {image.size[1]}'))))
    if view!=[0,0,*image.size]:raise ValueError('Visual optimization requires a frame-local pixel viewBox')
    ids={e.get('id'):e for e in image.vector.iter() if e.get('id')};shapes=[]
    def visit(node,matrix,style,active=(),output=None):
        if output is None:output=shapes
        tag=node.tag.rsplit('}',1)[-1]
        if tag in ('defs','title','desc'):return
        allowed={'id','transform','opacity','clip-path','d','href','x','y','width','height','viewBox','version',*DEFAULT}
        if any(k.rsplit('}',1)[-1] not in allowed for k in node.attrib):raise ValueError('Unsupported SVG optimization attribute')
        if node.get('vector-effect','none')!='none':raise ValueError('Vector effects require the exact SVG path')
        if float(node.get('opacity','1'))!=1:
            clone=deepcopy(node);opacity=clone.attrib.pop('opacity');children=[]
            visit(clone,matrix,style,active,children)
            output.append((None,{'opacity':opacity,'children':children}));return
        current=product(matrix,transform(node.get('transform')))
        paint={**style,**{k:v.lower() for k,v in node.attrib.items() if k in DEFAULT}}
        if any(v!='none' and not re.fullmatch('#[0-9a-f]{6}',v) for k,v in paint.items() if k in ('fill','stroke')):raise ValueError('Visual optimization requires solid RGB paint')
        if 'clip-path' in node.attrib:
            match=re.fullmatch(r'url\(\s*[\'\"]?#([^\'\") ]+)[\'\"]?\s*\)',node.get('clip-path'))
            if match is None:raise ValueError('Unsupported clipping reference')
            clip=ids[match[1]]
            if len(clip)!=1 or clip[0].tag!=TAG+'path' or clip.get('clipPathUnits','userSpaceOnUse')!='userSpaceOnUse':raise ValueError('Complex clipping')
            c=clip[0];commands=parse(c.get('d'));points=[point(product(current,transform(c.get('transform'))),p) for _,ps in commands for p in ps]
            expected={(0,0),(image.size[0],0),(image.size[0],image.size[1]),(0,image.size[1])}
            area=abs(sum(a[0]*b[1]-a[1]*b[0] for a,b in zip(points,points[1:]+points[:1])))/2
            if any(cmd not in ('M','L','Z') for cmd,ps in commands) or {(round(x,4),round(y,4)) for x,y in points}!=expected or abs(area-image.size[0]*image.size[1])>.001:
                clone=deepcopy(node);clone.attrib.pop('clip-path');children=[]
                visit(clone,matrix,style,active,children)
                copied=deepcopy(clip);copied.attrib.pop('id',None)
                clip_matrix=product(current,transform(copied.attrib.pop('transform',None)))
                for child in copied:
                    placement=product(clip_matrix,transform(child.get('transform')))
                    child.set('transform','matrix('+','.join(map(str,placement))+')')
                output.append((None,{'clip':copied,'children':children}));return
        if tag=='use':
            href=node.get('href',node.get('{http://www.w3.org/1999/xlink}href'))[1:]
            if href in active:raise ValueError('Reference cycle')
            visit(ids[href],product(current,(1,0,0,1,float(node.get('x',0)),float(node.get('y',0)))),paint,(*active,href),output);return
        if tag in ('g','svg'):
            for child in node:visit(child,current,paint,active,output)
            return
        if tag!='path':raise ValueError('Unsupported shape '+tag)
        paint['_matrix']=current
        geometry=parse(node.get('d',''))
        output.append((geometry,paint))
    visit(image.vector,IDENTITY,DEFAULT)
    return shapes
def close(geometry):
    result=list(geometry)
    if result[-1][0]=='Z':result.pop()
    first=result[0][1][0];last=result[-1]
    if last[0]=='L' and math.dist(first,last[1][-1])<1e-5:result.pop()
    return result+[('Z',())]
def merge(shapes):
    result=[];at=0
    while at<len(shapes):
        geometry,paint=shapes[at];at+=1
        if geometry is None:
            result.append((None,{**paint,'children':merge(paint['children'])}));continue
        if at<len(shapes) and paint['stroke']=='none' and paint['fill']!='none':
            other,outline=shapes[at]
            if other is not None and outline['fill']=='none' and outline['stroke']!='none' and paint['_matrix']==outline['_matrix'] and close(geometry)==close(other):
                geometry=close(other);paint={**outline,'fill':paint['fill'],'fill-rule':paint['fill-rule'],'fill-opacity':paint['fill-opacity']};at+=1
        if paint['stroke']=='none' and paint['fill']!='none':geometry=close(geometry)
        result.append((geometry,paint))
    return result
def canonical(geometry,precision):
    origin=geometry[0][1][0];points=[p for _,ps in geometry for p in ps]
    direction=next((ps[-1] for _,ps in geometry[1:] if ps and math.dist(origin,ps[-1])>2),max(points,key=lambda p:math.dist(origin,p)))
    dx=direction[0]-origin[0];dy=direction[1]-origin[1];length=math.hypot(dx,dy)
    c,s=(dx/length,dy/length) if length>1e-8 else (1,0)
    result=[];last=None
    for cmd,ps in geometry:
        local=tuple((round((p[0]-origin[0])*c+(p[1]-origin[1])*s,precision),round(-(p[0]-origin[0])*s+(p[1]-origin[1])*c,precision)) for p in ps)
        if cmd=='C' and last and max(math.dist(last,p) for p in local)<.001:continue
        result.append((cmd,local))
        if local:last=local[-1]
    d=''.join(cmd+' '.join(num(v,precision) for p in ps for v in p) for cmd,ps in result)
    return d,(c,s,-s,c,*origin)
def optimize(frames,precision=3):
    width=max(image.size[0] for _,image in frames);height=max(image.size[1] for _,image in frames)
    columns=max(1,min(math.ceil(math.sqrt(len(frames))),16384//width));rows=math.ceil(len(frames)/columns)
    if height*rows>16384:raise ValueError('Optimized vector sheet exceeds the source limit')
    definitions=ET.Element(TAG+'defs');root=ET.Element(TAG+'svg',{'width':str(width*columns),'height':str(height*rows)});root.append(definitions)
    geometry_ids={};paint_ids={};stats=Counter();candidates={}
    for index,(identifier,image) in enumerate(frames):
        shapes=merge(flat(image))
        viewport=ET.SubElement(root,TAG+'svg',{'id':identifier,'width':str(image.size[0]),'height':str(image.size[1]),'viewBox':f'0 0 {image.size[0]} {image.size[1]}','x':str(index%columns*width),'y':str(index//columns*height)})
        def emit(shapes,parent):
          for geometry,paint in shapes:
            if geometry is None:
                if 'clip' in paint:
                    clip=deepcopy(paint['clip']);cid='c'+str(len(definitions));clip.set('id',cid);definitions.append(clip)
                    group=ET.SubElement(parent,TAG+'g',{'clip-path':'url(#'+cid+')'})
                else:group=ET.SubElement(parent,TAG+'g',{'opacity':paint['opacity']})
                emit(paint['children'],group);continue
            geometry=clean(geometry)
            canonical_d,matrix=canonical(geometry,5)
            values=tuple(map(float,re.findall(NUMBER,canonical_d)))
            topology=''.join(re.findall('[A-DF-Za-df-z]',canonical_d));tolerance=.02
            found=None
            rawpoints=[p for _,ps in geometry for p in ps]
            for entry in candidates.get(topology,[]):
                if len(values)==len(entry[0]) and all(abs(a-b)<=tolerance for a,b in zip(values,entry[0])):
                    mapping=product(matrix,entry[2])
                    if len(entry[3])==len(rawpoints) and all(math.dist(point(mapping,a),b)<.008 for a,b in zip(entry[3],rawpoints)):found=entry;break
            if found is None:
                gid='p'+str(len(geometry_ids));geometry_ids[gid]=gid
                origin=geometry[0][1][0]
                d=path_text(geometry,origin,precision)
                orientation=(*matrix[:4],0,0)
                ET.SubElement(definitions,TAG+'path',{'id':gid,'d':d})
                found=(values,gid,inverse(orientation),[(p[0]-origin[0],p[1]-origin[1]) for p in rawpoints]);candidates.setdefault(topology,[]).append(found)
            gid=found[1];matrix=product(paint['_matrix'],product(matrix,found[2]))
            attrs={k:v for k,v in paint.items() if k in DEFAULT and v!=DEFAULT[k]}
            if paint['stroke']=='none':attrs={k:v for k,v in attrs.items() if not k.startswith('stroke')}
            signature=(gid,tuple(sorted(attrs.items())))
            if signature not in paint_ids:
                pid='s'+str(len(paint_ids));paint_ids[signature]=pid;ET.SubElement(definitions,TAG+'use',{'id':pid,'href':'#'+gid,**attrs})
            attrs={'href':'#'+paint_ids[signature]};placement=matrix_text(matrix)
            if placement:attrs['transform']=placement
            ET.SubElement(parent,TAG+'use',attrs)
            stats['instances']+=1
        emit(shapes,viewport)
    # Fold a singly-used geometry definition into its painted definition.
    uses=Counter(node.get('href') for node in definitions if node.tag==TAG+'use')
    by_id={node.get('id'):node for node in definitions}
    for painted in list(definitions):
        href=painted.get('href')
        if painted.tag==TAG+'use' and uses[href]==1 and href[1:] in by_id and by_id[href[1:]].tag==TAG+'path':
            shape=by_id[href[1:]];painted.tag=TAG+'path';painted.set('d',shape.get('d'));painted.attrib.pop('href');definitions.remove(shape)
    factor_groups(root)
    stats.update({'geometries':len(geometry_ids),'paints':len(paint_ids)})
    return ET.tostring(root,encoding='utf-8',xml_declaration=True),dict(stats)

def factor_groups(root):
    definitions=root[0]
    for iteration in range(100):
        pairs={}
        for parent in list(root.iter()):
            if parent is definitions or parent in list(definitions):continue
            children=list(parent)
            for a,b in zip(children,children[1:]):
                if a.tag!=TAG+'use' or b.tag!=TAG+'use':continue
                first=transform(a.get('transform'));second=transform(b.get('transform'))
                rel=product(inverse(first),second)
                key=(a.get('href'),b.get('href'),tuple(round(v,4 if i<4 else 2) for i,v in enumerate(rel)))
                pairs.setdefault(key,[]).append((parent,a,b,rel))
        options=[(len(v),k,v) for k,v in pairs.items() if len(v)>=4]
        if not options:break
        _,key,items=max(options,key=lambda x:x[0])
        identifier='g'+str(iteration);group=ET.SubElement(definitions,TAG+'g',{'id':identifier})
        ET.SubElement(group,TAG+'use',{'href':key[0]})
        relative=matrix_text(items[0][3]);attrs={'href':key[1]}
        if relative:attrs['transform']=relative
        ET.SubElement(group,TAG+'use',attrs)
        for parent,a,b,rel in items:
            children=list(parent)
            if a not in children or b not in children or children.index(b)!=children.index(a)+1:continue
            index=children.index(a);replacement=ET.Element(TAG+'use',{'href':'#'+identifier})
            if a.get('transform'):replacement.set('transform',a.get('transform'))
            parent.remove(a);parent.remove(b);parent.insert(index,replacement)

