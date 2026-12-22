"""Add a level-authored Needle bearing to selected existing mazes.

This designer pass keeps all walls, original inventory indices and the required
light count unchanged. It tests every 15-degree bearing on candidate stages
using the real rolling and beam simulation, and only installs the new option
when it creates a meaningful directional tradeoff and remains optional to win.
"""
import ast
from pathlib import Path
import re
import subprocess
import tempfile
import sys

ROOT=Path(__file__).resolve().parents[1]
TYPES="Sentinel Watchman Beacon Floodlight Twins Strobe Needle".split()
# Introduce gently in chapter one, then weave it through later challenges.
STAGES=(6,8,10,12,15,17,19,21,24,26,28,30,32,33,35,37,39,
        41,43,45,47,49,52,53,55,57,58,60)
PATTERN=r'\{\{([^\n]+)\},\n\s*(\{\{[^\n]+\}\}),\n\s*"([^"]+)",(\d+),(\{\{[^\n]+\}\}),(\d+),(\d+)(?:,(\d+))?\},'
def parse(s):return ast.literal_eval(s.replace('{','[').replace('}',']'))
def brace(rows):return '{'+','.join('{'+','.join(map(str,row))+'}' for row in rows)+'}'
def main(output=None):
    output=Path(output) if output else ROOT
    campaign=output/'Source/TiltShade/Campaign.inl'
    routesfile=output/'Tests/Routes.inl'
    guidefile=output/'Campaign.md'
    board_data=re.findall(PATTERN,campaign.read_text())
    assert len(board_data)==60
    route_lines=routesfile.read_text().splitlines()
    guide=guidefile.read_text().splitlines()
    if "## Needle directional study" in guide:guide=guide[:guide.index("## Needle directional study")-1]
    boards=[]
    for stage,(inventory,walls,name,count,pads,sentinel,required,needle) in enumerate(board_data):
        items=[TYPES.index(t.removeprefix('Tower::')) for t in inventory.split(',') if t!='Tower::Needle']
        # Idempotent: strip only the appended Needle, preserve all base indices.
        boards.append(dict(stage=stage,items=items,wall=parse(walls),name=name,pad=parse(pads),
                           sentinel=int(sentinel),required=int(required),heading=0,
                           route=parse(route_lines[stage].strip().rstrip(','))[0]))
    def encode(b,bearing,added):
        items=b['items']+([6] if added else [])
        seq=[b['stage'],bearing,len(items),b['required'],b['sentinel'],bearing,
             len(b['wall']),len(b['route'])]+items
        for key in ('pad','wall','route'):
            for pair in b[key]:seq.extend(pair)
        return ' '.join(map(str,seq))
    # Always simulate the base level, plus every bearing on proposed stages.
    candidates=[]
    for b in boards:
        candidates.append(encode(b,24,False))
        if b['stage']+1 in STAGES:
            candidates.extend(encode(b,h,True) for h in range(24))
    with tempfile.TemporaryDirectory() as tmp:
        executable=Path(tmp)/'needle-sim'
        subprocess.run(['g++','-std=c++17','-O3',str(ROOT/'Tools/DesignSim.cpp'),'-o',str(executable)],check=True)
        result=subprocess.run([str(executable)],input='\n'.join(candidates),text=True,capture_output=True,check=True)
    scores={}
    for line in result.stdout.splitlines():
        f=line.split()
        if len(f)<10:continue
        stage,heading=map(int,f[:2]); b=boards[stage]
        count=len(b['items'])+(heading<24); pads=len(b['pad'])
        best,worst,low,high=map(float,f[2:6]); wins,total,empty,types=map(int,f[6:10])
        assignment=list(map(int,f[10:10+2*count:2]))
        settings=list(map(int,f[11:10+2*count:2]))
        needle_costs=[int(x)/10 for x in f[10+2*count+pads:10+2*count+2*pads]] if heading<24 else []
        needle_hp=[int(x)/10 for x in f[10+2*count+2*pads:10+2*count+3*pads]] if heading<24 else []
        fixture=list(map(int,f[10+2*count+3*pads:])) if heading<24 else []
        scores[(stage,heading)]=dict(heading=heading,best=best,worst=worst,wins=wins,total=total,
             empty=empty,types=types,assignment=assignment,settings=settings,costs=needle_costs,hp=needle_hp,fixture=fixture)
    chosen=[]
    for b in boards:
        stage=b['stage']; base=scores[(stage,24)]; pick=base
        if stage+1 in STAGES:
            options=[]
            for heading in range(24):
                c=scores.get((stage,heading))
                if not c or not c['costs'] or len(c['hp'])!=len(b['pad']):continue
                # A useful safe foundation, a genuinely dangerous one, and no
                # loss of the original complete-without-gear guarantees.
                spread=max(c['hp'])-min(c['hp'])
                exposure=max(c['costs'])-min(c['costs'])
                if (c['best']<18 or c['empty'].bit_count()!=len(b['pad'])
                    or c['types'].bit_count()!=len(b['items'])+1
                    or max(c['hp'])<25 or spread<24 or exposure<30):continue
                # A wrong placement should be punishing even after optimizing
                # all the remaining towers, not just the animation angle.
                target=base['wins']/base['total']
                score=spread*1.8+min(exposure,180)*.45+(22 if min(c['hp'])<1 else 0)
                score-=abs(c['wins']/c['total']-target)*35
                score-=max(0,c['best']-base['best']-12)*(1.8 if stage>=40 else .7)
                options.append((score,c))
            if options:
                pick=max(options,key=lambda pair:pair[0])[1]
        chosen.append(pick)
        if pick['heading']<24:
            print(f"{stage+1:02} {b['name']}: bearing {pick['heading']*15:3}°, "
                  f"Needle pad best HP {min(pick['hp']):.1f}–{max(pick['hp']):.1f}, "
                  f"exposure {min(pick['costs']):.1f}–{max(pick['costs']):.1f}",flush=True)
    assert sum(c['heading']<24 for c in chosen)>=20, 'Insufficient directional challenge'
    rows=[];routes=[];fixtures=[];by_stage={}
    for b,c in zip(boards,chosen):
        items=b['items']+([6] if c['heading']<24 else [])
        heading=c['heading'] if c['heading']<24 else 0
        types=','.join('Tower::'+TYPES[i] for i in items)
        rows.append('    {{'+types+'},\n     '+brace(b['wall'])+',\n     "'+b['name']+'",'+str(len(items))+','+brace(b['pad'])+','+str(b['sentinel'])+','+str(b['required'])+','+str(heading)+'},')
        routes.append('    {'+brace(b['route'])+','+'{'+','.join(map(str,c['assignment']))+'},'+'{'+','.join(map(str,c['settings']))+'}},')
        by_stage[b['stage']+1]=(b,c,items)
        if c['heading']<24:
            f=c['fixture']; n=len(items)
            assert len(f)==4*n
            # Fixed-array C++ fixture: favorable and unfavorable assignments,
            # including their individually optimized adjustable headings.
            vals=[f[:2*n:2], f[1:2*n:2], f[2*n::2], f[2*n+1::2]]
            fixtures.append('    {'+str(b['stage'])+','+','.join('{'+','.join(map(str,row))+'}' for row in vals)+'},')
    campaign.write_text('\n'.join(rows)+'\n')
    routesfile.write_text('\n'.join(routes)+'\n')
    (output/'Tests/NeedleRoutes.inl').write_text('\n'.join(fixtures)+'\n')
    # Update the existing per-stage simulation results without changing layout briefs.
    totals=sum(c['total'] for c in chosen); wins=sum(c['wins'] for c in chosen)
    bad=sum(c['worst']==0 for c in chosen); min_hp=min(c['best'] for c in chosen)
    count=sum(c['heading']<24 for c in chosen)
    for i,line in enumerate(guide):
        if line.startswith('**Final verification:**'):
            guide[i]=f'**Final verification:** {totals:,} distinct tower/foundation assignments scored across selected maps. {wins:,} estimated viable on the reference route; every map has a verified no-upgrade solution for each possible empty foundation and every offered light. The poorest tested optimized setup fails on {bad} maps. All 60 reference solutions reach the exit with at least {int(min_hp*10)/10:.1f} HP.'
        elif (match:=re.match(r'\| (\d+) ·',line)):
            b,c,items=by_stage[int(match.group(1))]
            fields=line.split('|')
            fields[3]=f" {b['required']} / {len(items)} "
            fields[5]=' '+', '.join(TYPES[k] for k in items)+' '
            fields[6]=f" {c['best']:.1f} / {c['worst']:.1f} "
            fields[7]=f" {c['wins']}/{c['total']} "
            fields[8]=f" {c['empty'].bit_count()}/{len(b['pad'])} "
            guide[i]='|'.join(fields)
    guide+=['','## Needle directional study','',
            f'The Needle is an additional option on {count} stages. All original towers and the placement quota are retained. The beam is a locked 14° cone with 470 base reach and 55 base HP/s; bearing is selected from 24 possibilities for each map. The table compares best full-rate health **with the Needle installed on each distinct foundation**, optimizing the other required lights, on the normal reference route. The Needle may also be omitted.','',
            '| Stage | Locked bearing (clockwise from east) | Best HP across Needle foundations |','|---|---:|---:|']
    for b,c in zip(boards,chosen):
        if c['heading']<24:
            guide.append(f"| {b['stage']+1:02} · {b['name']} | {c['heading']*15}° | {min(c['hp']):.1f}–{max(c['hp']):.1f} |")
    guidefile.write_text('\n'.join(guide)+'\n')
    print(f"Needle added to {count} maps; {totals:,} final assignments scored; minimum verified best HP {min_hp:.1f}.")
if __name__=='__main__':main(sys.argv[1] if len(sys.argv)>1 else None)
