"""Geometry and serialization for the bounded static SVG optimization profile."""
import math
import re

NUMBER=r'[-+]?(?:\d*\.\d+|\d+\.?\d*)(?:[eE][-+]?\d+)?'
IDENTITY=(1,0,0,1,0,0)
DEFAULT={'fill':'#000000','stroke':'none','stroke-width':'1','stroke-linecap':'butt','stroke-linejoin':'miter','stroke-miterlimit':'4','fill-rule':'nonzero','fill-opacity':'1','stroke-opacity':'1','vector-effect':'none'}
def num(n,digits=5):return f'{n:.{digits}f}'.rstrip('0').rstrip('.') if abs(n)>=.5*10**-digits else '0'
def compact_numbers(values,digits=3):
    result=''
    for v in values:
        s=num(v,digits)
        if s.startswith('0.'):s=s[1:]
        elif s.startswith('-0.'):s='-'+s[2:]
        if result and not s.startswith('-'):result+=' '
        result+=s
    return result
def path_text(geometry,origin=(0,0),digits=3):
    result='';last=(0,0);previous=None;start=None
    for cmd,ps in geometry:
        ps=tuple((p[0]-origin[0],p[1]-origin[1]) for p in ps)
        if cmd=='Z':result+='Z';last=start;previous=None;continue
        options=[(cmd,compact_numbers([v for p in ps for v in p],digits)),(cmd.lower(),compact_numbers([p[i]-last[i] for p in ps for i in range(2)],digits))]
        if cmd=='L':
            if abs(ps[0][1]-last[1])<1e-8:options.extend([('H',num(ps[0][0],digits)),('h',num(ps[0][0]-last[0],digits))])
            if abs(ps[0][0]-last[0])<1e-8:options.extend([('V',num(ps[0][1],digits)),('v',num(ps[0][1]-last[1],digits))])
        values=[]
        for c,body in options:
            rendered=(' ' if c==previous and c not in 'mM' and not body.startswith('-') else '' if c==previous and c not in 'mM' else c)+body
            values.append((rendered,c))
        rendered,previous=min(values,key=lambda x:len(x[0]));result+=rendered;last=ps[-1]
        if cmd=='M':start=last
    return result
def clean(geometry,tolerance=.002):
    out=[];current=(0,0);start=current
    for cmd,ps in geometry:
        if cmd=='C':
            if max(math.dist(current,p) for p in ps)<tolerance:continue
            end=ps[-1];length=math.dist(current,end)
            if length>tolerance:
                dx,dy=end[0]-current[0],end[1]-current[1]
                if all(abs((p[0]-current[0])*dy-(p[1]-current[1])*dx)/length<=tolerance and -.0001<=(p[0]-current[0])*dx+(p[1]-current[1])*dy<=length*length+.0001 for p in ps[:2]):cmd='L';ps=(end,)
        out.append((cmd,ps))
        if cmd=='M':start=ps[0]
        if ps:current=ps[-1]
        if cmd=='Z':current=start
    return out
def product(a,b):
    x,y,z,w,e,f=a;u,v,s,t,g,h=b
    return (x*u+z*v,y*u+w*v,x*s+z*t,y*s+w*t,x*g+z*h+e,y*g+w*h+f)
def point(m,p):return (m[0]*p[0]+m[2]*p[1]+m[4],m[1]*p[0]+m[3]*p[1]+m[5])
def inverse(m):
    a,b,c,d,e,f=m;det=a*d-b*c
    return (d/det,-b/det,-c/det,a/det,(c*f-d*e)/det,(b*e-a*f)/det)
def matrix_text(m):
    a,b,c,d,x,y=m
    if max(abs(a-1),abs(b),abs(c),abs(d-1))<1e-7:
        return '' if abs(x)+abs(y)<1e-7 else 'translate('+num(x,3)+' '+num(y,3)+')'
    return 'matrix('+','.join(num(v,6 if n<4 else 3) for n,v in enumerate(m))+')'
def transform(value):
    result=IDENTITY
    for op,body in re.findall(r'([A-Za-z]+)\s*\(([^)]*)\)',value or ''):
        v=list(map(float,re.findall(NUMBER,body)))
        if op=='matrix':m=tuple(v)
        elif op=='translate':m=(1,0,0,1,v[0],v[1] if len(v)>1 else 0)
        elif op=='scale':m=(v[0],0,0,v[1] if len(v)>1 else v[0],0,0)
        elif op=='rotate':
            a=math.radians(v[0]);m=(math.cos(a),math.sin(a),-math.sin(a),math.cos(a),0,0)
            if len(v)==3:m=product(product((1,0,0,1,v[1],v[2]),m),(1,0,0,1,-v[1],-v[2]))
        else:raise ValueError('Unsupported transform '+op)
        result=product(result,m)
    return result
def parse(d):
    tokens=re.findall('[A-DF-Za-df-z]|'+NUMBER,d);out=[];at=0;cmd=None;current=(0,0);start=current
    counts={'M':2,'L':2,'H':1,'V':1,'C':6,'Q':4,'S':4}
    while at<len(tokens):
        if tokens[at].isalpha():cmd=tokens[at];at+=1
        upper=cmd.upper();relative=cmd.islower()
        if upper=='Z':out.append(('Z',()));current=start;cmd=None;continue
        if upper not in counts:raise ValueError('Unsupported path command '+cmd)
        count=counts[upper];v=list(map(float,tokens[at:at+count]));at+=count
        if upper=='H':points=[(v[0]+(current[0] if relative else 0),current[1])];upper='L'
        elif upper=='V':points=[(current[0],v[0]+(current[1] if relative else 0))];upper='L'
        else:points=[(v[i]+(current[0] if relative else 0),v[i+1]+(current[1] if relative else 0)) for i in range(0,count,2)]
        if upper=='S':
            previous=out[-1][1][-2] if out and out[-1][0]=='C' else current
            points.insert(0,(2*current[0]-previous[0],2*current[1]-previous[1]));upper='C'
        if upper=='Q':
            control,end=points
            points=[tuple(current[i]+(control[i]-current[i])*2/3 for i in range(2)),tuple(end[i]+(control[i]-end[i])*2/3 for i in range(2)),end];upper='C'
        out.append((upper,tuple(points)));current=points[-1]
        if upper=='M':start=current;cmd='l' if relative else 'L'
    return out
