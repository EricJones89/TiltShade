"""Refine the authored campaign into a connected, right-angle metal labyrinth.

Wall exchanges are restricted to non-reference-route edges, avoid foundations,
maintain cell connectivity and reject newly trivial shortcuts. Every candidate
is scored by actual game simulation before its shape is accepted.
"""
import random
from pathlib import Path
from collections import defaultdict
import re
import subprocess
import tempfile
import sys
from needle_design import ROOT, TYPES, PATTERN, parse, brace
import campaign as geometry

def to_edge(w):
    x,y,a,b=w
    if a>b:
        u=x//100;v=(y+8)//100
        return ((u,v-1),(u,v))
    u=(x+8)//100;v=y//100
    return ((u-1,v),(u,v))

def to_wall(e):
    (x,y),(u,v)=e
    return (100*u-8,100*y,16,100) if x!=u else (100*x,100*v-8,100,16)

def endpoints(e):
    (x,y),(u,v)=e
    return ((u,y),(u,y+1)) if x!=u else ((x,v),(x+1,v))

def visual_score(blocked):
    vertex=defaultdict(list)
    for e in blocked:
        a,b=endpoints(e);axis=int(a[0]!=b[0])
        vertex[a].append(axis);vertex[b].append(axis)
    corners=sum(len(set(v))==2 for v in vertex.values())
    ends=sum(len(v)==1 and p[0] not in (0,12) and p[1] not in (0,6) for p,v in vertex.items())
    junctions=sum(len(v)==3 for v in vertex.values())
    crosses=sum(len(v)==4 for v in vertex.values())
    isolated=sum(all(len(vertex[p])==1 and p[0] not in (0,12) and p[1] not in (0,6) for p in endpoints(e)) for e in blocked)
    # Count excessive straight segments. Bent connected structures are
    # rewarded, but avoid branching into a visually dense tangle.
    runs=0
    for e in blocked:
        a,b=endpoints(e);axis=int(a[0]!=b[0])
        if len(vertex[a])==2 and vertex[a][0]==vertex[a][1] and len(vertex[b])==2 and vertex[b][0]==vertex[b][1]:
            runs+=1
    return corners*5+junctions*1.5-ends*2.5-isolated*5-crosses*2-runs*1.4

def eligible_edge(e,pads):
    x,y,w,h=to_wall(e)
    for px,py in pads:
        if x-19<px<x+w+19 and y-19<py<y+h+19:return False
    return True

def candidates(board,variants=12):
    initial=set(map(to_edge,board['walls']))
    route=[((p[0]-50)//100,(p[1]-50)//100) for p in board['route']]
    protected=set(tuple(sorted(pair)) for pair in zip(route,route[1:]))
    eligible=set(e for e in geometry.edges if e not in protected and eligible_edge(e,board['pads']))
    original=visual_score(initial)
    result=[(initial,original)]
    seen={frozenset(initial)}
    for n in range(variants):
        rng=random.Random(84183+board['stage']*1009+n*101)
        blocked=set(initial);score=original
        # Hill-climb from the exact existing plan rather than invent random
        # obstacle locations. Keep each candidate only if topology improves.
        for step in range(160):
            if len(initial^blocked)>=16:break
            remove=rng.choice(sorted(blocked))
            open_edges=sorted(eligible-blocked)
            if not open_edges:break
            add=rng.choice(open_edges)
            trial=blocked-{remove}|{add}
            v=visual_score(trial)
            if v<=score:continue
            path=geometry.path(trial)
            if not path or len(path)<len(route)-2:continue
            blocked=trial;score=v
        key=frozenset(blocked)
        if score>original and key not in seen:
            seen.add(key);result.append((blocked,score))
    return result

def main(output=None):
    output=Path(output) if output else ROOT
    cp=output/'Source/TiltShade/Campaign.inl'
    rp=output/'Tests/Routes.inl'
    gp=output/'Campaign.md'
    data=re.findall(PATTERN,cp.read_text())
    routes=rp.read_text().splitlines()
    assert len(data)==len(routes)==60
    boards=[];drafts=[];meta={}
    for stage,(inventory,walls,name,count,pads,sentinel,required,needle) in enumerate(data):
        items=[TYPES.index(t.removeprefix('Tower::')) for t in inventory.split(',')]
        b=dict(stage=stage,items=items,walls=parse(walls),name=name,pads=parse(pads),
               sentinel=int(sentinel),required=int(required),needle=int(needle or 0),
               route=parse(routes[stage].strip().rstrip(','))[0])
        boards.append(b)
        for ident,(blocked,shape) in enumerate(candidates(b)):
            # Keep the existing ordering in the baseline for exact reproduction.
            material=b['walls'] if ident==0 else sorted(map(to_wall,blocked))
            seq=[stage,ident,len(items),b['required'],b['sentinel'],b['needle'],len(material),len(b['route'])]+items
            for arr in (b['pads'],material,b['route']):
                for row in arr:seq.extend(row)
            drafts.append(' '.join(map(str,seq)));meta[(stage,ident)]=(material,shape)
    with tempfile.TemporaryDirectory() as tmp:
        exe=Path(tmp)/'maze-refine'
        subprocess.run(['g++','-std=c++17','-O3',str(ROOT/'Tools/DesignSim.cpp'),'-o',str(exe)],check=True)
        sim=subprocess.run([str(exe)],input='\n'.join(drafts),text=True,capture_output=True,check=True)
    by_stage=defaultdict(list)
    for line in sim.stdout.splitlines():
        f=line.split()
        if len(f)<10:continue
        stage,ident=map(int,f[:2]);b=boards[stage];n=len(b['items']);m=len(b['pads'])
        best,worst=map(float,f[2:4]);wins,total,empty,types=map(int,f[6:10])
        if best<18 or wins<2 or empty.bit_count()!=m or types.bit_count()!=n:continue
        assignment=list(map(int,f[10:10+2*n:2]));aim=list(map(int,f[11:10+2*n:2]))
        tail=10+2*n+m
        costs=[int(x)/10 for x in f[tail:tail+m]] if 6 in b['items'] else []
        hp=[int(x)/10 for x in f[tail+m:tail+2*m]] if costs else []
        fixture=list(map(int,f[tail+2*m:])) if costs else []
        if costs and (max(hp)<25 or max(hp)-min(hp)<24):continue
        material,shape=meta[(stage,ident)]
        by_stage[stage].append(dict(id=ident,walls=material,shape=shape,best=best,worst=worst,
          wins=wins,total=total,empty=empty,types=types,assignment=assignment,aim=aim,hp=hp,fixture=fixture))
    chosen=[];changed=0
    for b in boards:
        choices=by_stage[b['stage']]
        base=next((c for c in choices if c['id']==0),None)
        if base is None:raise ValueError(f"Existing stage {b['stage']+1} failed")
        def score(c):
            # Keep a meaningful failure case, preserve late-stage difficulty,
            # and prefer the precise new connected aesthetic over entropy.
            if base['worst']==0 and c['worst']>3:return -1e9
            if c['best']<max(18,base['best']-30):return -1e9
            if c['hp'] and min(base['hp'])<1 and min(c['hp'])>3:return -1e9
            difficulty=abs(c['wins']/c['total']-base['wins']/base['total'])
            return c['shape']-base['shape']-difficulty*24-abs(c['best']-base['best'])*.16
        c=max(choices,key=score)
        chosen.append(c);changed+=c['id']>0
        print(f"{b['stage']+1:02} {b['name']}: {len(choices)} viable drafts, shape +{c['shape']-base['shape']:.1f}; best HP {c['best']:.1f}",flush=True)
    assert changed>=45
    board_lines=[];route_lines=[];fixtures=[]
    for b,c in zip(boards,chosen):
        types=','.join('Tower::'+TYPES[i] for i in b['items'])
        board_lines.append('    {{'+types+'},\n     '+brace(c['walls'])+',\n     "'+b['name']+'",'+str(len(b['items']))+','+brace(b['pads'])+','+str(b['sentinel'])+','+str(b['required'])+','+str(b['needle'])+'},')
        route_lines.append('    {'+brace(b['route'])+','+'{'+','.join(map(str,c['assignment']))+'},'+'{'+','.join(map(str,c['aim']))+'}},')
        if c['hp']:
            n=len(b['items']);f=c['fixture']
            assert len(f)==4*n
            vals=[f[:2*n:2],f[1:2*n:2],f[2*n::2],f[2*n+1::2]]
            fixtures.append('    {'+str(b['stage'])+','+','.join('{'+','.join(map(str,row))+'}' for row in vals)+'},')
    cp.write_text('\n'.join(board_lines)+'\n');rp.write_text('\n'.join(route_lines)+'\n')
    (output/'Tests/NeedleRoutes.inl').write_text('\n'.join(fixtures)+'\n')
    guide=gp.read_text().splitlines()
    total=sum(c['total'] for c in chosen);wins=sum(c['wins'] for c in chosen)
    bad=sum(c['worst']==0 for c in chosen);min_hp=min(c['best'] for c in chosen)
    in_needle=False
    for i,line in enumerate(guide):
        if line.startswith('**Final verification:**'):
            guide[i]=f'**Final verification:** {total:,} distinct tower/foundation assignments scored across selected maps. {wins:,} estimated viable on the reference route; each map has a verified no-upgrade solution for each possible empty foundation and every offered tower. The poorest tested optimized setup fails on {bad} maps. All 60 reference solutions reach the exit with at least {int(min_hp*10)/10:.1f} HP.'
        elif line.startswith('## Needle directional study'):in_needle=True
        elif (match:=re.match(r'\| (\d+) ·',line)):
            index=int(match.group(1))-1;b=boards[index];c=chosen[index]
            if in_needle:
                guide[i]=f"| {index+1:02} · {b['name']} | {b['needle']*15}° | {min(c['hp']):.1f}–{max(c['hp']):.1f} |"
            else:
                fields=line.split('|')
                fields[6]=f" {c['best']:.1f} / {c['worst']:.1f} "
                fields[7]=f" {c['wins']}/{c['total']} "
                fields[8]=f" {c['empty'].bit_count()}/{len(b['pads'])} "
                guide[i]='|'.join(fields)
    guide+=['','## Connected metal maze refinement','',
            f'Compared {len(drafts)} candidate wall arrangements. {changed} of 60 maps gained additional connected corners and more continuous right-angle structures. Original reference routes, foundation positions, lighthouse types and locked bearings were preserved; candidate walls were kept out of foundations and all cells remain connected. Every final map has been replayed in the same 120 Hz simulation.']
    gp.write_text('\n'.join(guide)+'\n')
    print(f"Refined {changed} maps out of 60; {len(drafts)} drafts; min HP {min_hp:.1f}; {len(fixtures)} Needle fixtures.")
if __name__=='__main__':main(sys.argv[1] if len(sys.argv)>1 else None)
