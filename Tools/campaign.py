"""Bake deterministic boards and reference paths. Run from the repository root."""
import random
import math
import subprocess
import tempfile
import sys
import os
from pathlib import Path

chapters = [
    ("Breakwater", "First Light|Backwash|Twin Reefs|Flash Point|Night Watch|Mooring|Salt Steps|Slipway|Harbor Bell|Outer Gate"),
    ("Glass Sound", "Blue Channel|Glass Hook|Narrow Wake|Sailcloth|East Cut|Foam Line|Sandbar|Split Tide|Whitecaps|Sound Barrier"),
    ("Lantern Keys", "Lantern Row|Crosscurrent|Signal Hill|Drift Net|Four Corners|Black Buoy|Blind Bend|Chain Ferry|Low Water|Keyhole"),
    ("Storm Coast", "Squall|Rain Shadow|Spindrift|Riptide|Storm Eye|Swell|Broken Mast|Lightning Bay|Wind Shear|Landfall"),
    ("Midnight Strait", "Moon Pool|Silent Running|Dead Calm|Cold Front|Dark Mirror|Nocturne|Ink Trail|Starless|Last Ferry|Midnight Run"),
    ("Eclipse", "First Contact|Corona|Diamond Ring|Solar Wind|False Dawn|Penumbra|Red Horizon|Totality|Final Beacon|Lights Out")
]
towers = 'Sentinel Watchman Beacon Floodlight Twins Strobe'.split()
mixes = ['012 321 405 534 145 032 301 214 315 054',
         '013 312 045 123 510 413 524 143 501 415',
         '0123 0134 1235 0245 0345 1245 1234 0145 2345 1345',
         '1234 0145 0125 1345 0234 2345 0135 1245 0345 1345',
         '01234 01235 01245 01345 02345 12345 01245 12345 01345 12345',
         '012345 '*10]
# Curated draft IDs from the design review. Standard regeneration preserves
# these exact boards; set SHADE_RESELECT=1 to deliberately run a fresh review.
SELECTED_DRAFTS = (
    6, 5, 5, 2, 4, 1, 1, 2, 0, 1,
    3, 1, 6, 4, 9, 4, 4, 2, 9, 6,
    7, 5, 9, 2, 4, 9, 7, 8, 7, 5,
    2, 3, 4, 7, 3, 8, 6, 2, 9, 0,
    3, 4, 9, 3, 0, 3, 1, 7, 9, 3,
    1, 1, 6, 2, 4, 6, 0, 7, 0, 4,
)
WIDTH, HEIGHT = 12, 6
START, GOAL = (0, 3), (WIDTH-1, 0)
cells = [(x,y) for x in range(WIDTH) for y in range(HEIGHT)]
edges = [(a,b) for a in cells for b in cells if a<b and sum(abs(i-j) for i,j in zip(a,b))==1]

neighbors = {a: [] for a in cells}
for a,b in edges:
    neighbors[a].append(b)
    neighbors[b].append(a)

def path(blocked):
    paths={START:[START]}
    queue=[START]
    for a in queue:
        for b in neighbors[a]:
            if tuple(sorted((a,b))) in blocked: continue
            if b not in paths:
                paths[b]=paths[a]+[b]
                queue.append(b)
    return paths.get(GOAL) if len(paths)==len(cells) else None

def point(cell):
    return tuple(i*100+50 for i in cell)

def values(items):
    return '{'+','.join('{'+','.join(map(str,item))+'}' for item in items)+'}'


# A different spatial brief in every episode, repeated with progressively
# tighter passages, greater reach, and additional tower choices.
briefs=[
    ("Offset gates","Cross an exposed junction with two differently shielded foundations."),
    ("Switchback","Double back around a long wall; save health on the return leg."),
    ("Twin courts","Choose which of two open courts gets the spare foundation."),
    ("Three-way cut","Manage intersecting sightlines at staggered junctions."),
    ("Long avenue","Balance a long exposed lane against cover at its ends."),
    ("Pocket alleys","Use short protected bays separated by exposed crossings."),
    ("Hook passage","A hooked barrier changes protection on approach and departure."),
    ("Island blocks","Choose the safer flank around isolated rectangular blocks."),
    ("Dogleg","Two bends break sightlines without eliminating exposure."),
    ("Outer circuit","An extended perimeter route tests the entire loadout."),
]

def make_candidate(n,chapter,j,variant,inventory,required):
    rng=random.Random(947301+n*1009+variant*61)
    # Staggered gates are deliberate choke points, but chapter/episode
    # motifs give each section a different visual silhouette.
    for attempt in range(4000):
        if j in (1,4,7):
            # Crosswise precincts: serpentine streets running across the
            # full board, rather than every episode using vertical gates.
            rows=[rng.randrange(0,2),2]
            gaps=[rng.randrange(0,4),rng.randrange(8,12)]
            gates=[((x,y),(x,y+1)) for y,x in zip(rows,gaps)]
            blocked=[((x,y),(x,y+1)) for y,gap in zip(rows,gaps) for x in range(WIDTH) if x!=gap]
            motifs=[]
            for k,(y,gap) in enumerate(zip(rows,gaps)):
                # Offset vertical returns create an S, a long street or
                # islands depending on the episode's layout language.
                col=max(1,min(11,gap+(1 if k==0 else -1)))
                for dy in (-1,0,1):
                    yy=y+dy
                    if (k==0 and y>0 and yy==y and j!=4) or (k==1 and yy==y+1):
                        motifs.append(((col-1,yy),(col,yy)))
                if j==7 and k==1 and y+2<HEIGHT:
                    for dx in (0,1):
                        xx=max(0,min(11,col+dx))
                        motifs.append(((xx,y+1),(xx,y+2)))
            motifs=[e for e in dict.fromkeys(motifs) if e in edges and e not in blocked and e not in gates]
            blocked+=motifs
            pool=[e for e in edges if e not in blocked and e not in gates]
            blocked+=rng.sample(pool,max(0,10+chapter*2+j%3-len(motifs)))
        else:
            columns=[rng.randrange(1,4),rng.randrange(4,7),rng.randrange(7,11)]
            gaps=[rng.randrange(4,6),rng.randrange(0,2),rng.randrange(3,6)]
            if (j+chapter+variant)%2: gaps=[HEIGHT-1-y for y in gaps]
            gates=[((x,y),(x+1,y)) for x,y in zip(columns,gaps)]
            blocked=[((x,y),(x+1,y)) for x,gap in zip(columns,gaps) for y in range(HEIGHT) if y!=gap]
            motifs=[]
            for k,x in enumerate(columns):
                sign=1 if (k+j)%2 else -1
                row=max(1,min(5,gaps[k]+(-1 if (k+j)%2 else 1)))
                length=2+(j%3==1)
                # Hooks, courts, offset arms, and detached island blocks.
                for u in range(length):
                    cx=x+sign*u
                    if 0<=cx<WIDTH: motifs.append(((cx,row-1),(cx,row)))
                if j in (2,5,6,7,9):
                    vx=x+sign*(length-1)
                    if 0<=vx<WIDTH-1 and 0<=row<HEIGHT: motifs.append(((vx,row),(vx+1,row)))
                if j in (2,7):
                    for u in range(2):
                        cx=x+sign*u; r=max(1,min(5,row+2*sign))
                        if 0<=cx<WIDTH: motifs.append(((cx,r-1),(cx,r)))
            motifs=[e for e in dict.fromkeys(motifs) if e in edges and e not in blocked and e not in gates]
            blocked+=motifs
            pool=[e for e in edges if e not in blocked and e not in gates]
            blocked+=rng.sample(pool,max(0,11+chapter*2+j%3-len(motifs)))
        route=path(set(blocked))
        if route and 23+chapter<=len(route)<=39+chapter: break
    else: return None

    walls=[]
    for (x,y),(u,v) in blocked:
        walls.append((100*u-8,100*y,16,100) if x!=u else (100*x,100*v-8,100,16))
    # Route samples for choosing foundations with genuine sightlines.
    # Foundation clearance keeps the reference route physically open. Actual
    # exposure is measured in DesignSim.
    samples=[]
    for a,b in zip(route,route[1:]):
        x,y=point(a); u,v=point(b)
        samples.extend((x+(u-x)*t/4,y+(v-y)*t/4) for t in range(4))
    def visible(origin,target):
        dx,dy=(t-o for o,t in zip(origin,target))
        minx,maxx=sorted((origin[0],target[0])); miny,maxy=sorted((origin[1],target[1]))
        for x,y,w,h in walls:
            if x>maxx or x+w<minx or y>maxy or y+h<miny: continue
            lo,hi=0,1
            for o,d,l,size in zip(origin,(dx,dy),(x,y),(w,h)):
                if abs(d)<1e-8:
                    if not l<=o<=l+size: break
                    continue
                a,b=sorted(((l-o)/d,(l+size-o)/d))
                lo,hi=max(lo,a),min(hi,b)
                if lo>hi: break
            else: return False
        return True
    # Foundations can occupy sheltered bays or deliberately flank a
    # travelled corridor. Leave the marble a full collision-radius lane.
    # This avoids the earlier problem of all towers hiding off the route.
    centers=[point(c) for c in route]
    segments=list(zip(centers,centers[1:]))
    def segment_distance(p,a,b):
        x=max(min(a[0],b[0]),min(p[0],max(a[0],b[0])))
        y=max(min(a[1],b[1]),min(p[1],max(a[1],b[1])))
        return math.hypot(p[0]-x,p[1]-y)
    flank=[]
    for a,b in segments[2:-2]:
        mid=((a[0]+b[0])//2,(a[1]+b[1])//2)
        for sign in (-1,1):
            x=mid[0]+sign*(b[1]-a[1])*36//100
            y=mid[1]-sign*(b[0]-a[0])*36//100
            if not (25<x<1175 and 25<y<575):continue
            if any(wx-18<x<wx+w+18 and wy-18<y<wy+h+18 for wx,wy,w,h in walls):continue
            if any(segment_distance((x,y),u,v)<35 for u,v in segments):continue
            flank.append((x,y))
    rng.shuffle(flank)
    origins=list(dict.fromkeys(flank[:max(10,len(flank)//2)]+[point(c) for c in cells if c not in route]))
    options=[]
    for origin in origins:
        angles=[]
        for target in samples:
            dx,dy=target[0]-origin[0],target[1]-origin[1]
            dist=math.hypot(dx,dy)
            if dist<=350 and visible(origin,target):angles.append((dist,math.atan2(dy,dx)))
        if not angles:continue
        cone=[sum(d<=255*(1+.02*chapter) and math.cos(a-h*math.pi/4)>=math.cos(math.pi/8) for d,a in angles) for h in range(8)]
        exposure=sum(d<=195 for d,_ in angles)
        if exposure<4:continue
        options.append((origin,exposure,cone,origin in flank))
    if len(options)<required+1:return None
    pads=[]
    for k in range(required+1):
        pool=[o for o in options if all(math.dist(o[0],p[0])>78 for p in pads)]
        if not pool:return None
        def rank(o):
            c,exp,cone,near=o
            spacing=min([math.dist(c,p[0])/100 for p in pads] or [4])
            # Early stages retain one sheltered bay; later stages make
            # most foundations contest the marble's normal route.
            want=(14+chapter*2 if k!=required else 8+chapter*2)
            pressure=(12+chapter*2) if near and k<required else (3 if near else 0)
            return -abs(exp-want)+min(spacing,5)*2.2+pressure+rng.uniform(-7,7)
        pads.append(max(pool,key=rank))
    # Lock the Sentinel toward actual travelled lanes, deliberately not a
    # single global "safe" heading. Direction choice is part of level design.
    headings=[sum(p[2][h] for p in pads) for h in range(8)]
    target=max(headings)*(.55+.05*chapter)
    heading=min(range(8),key=lambda h:abs(headings[h]-target) if headings[h]>0 else 1000)
    return dict(stage=n-1,id=variant,inventory=inventory,required=required,heading=heading,
                walls=walls,route=list(map(point,route)),pads=[p[0] for p in pads])

def encode(c):
    data=[c['stage'],c['id'],len(c['inventory']),c['required'],c['heading'],0,len(c['walls']),len(c['route'])]
    data.extend(c['inventory'])
    for kind in ('pads','walls','route'):
        for p in c[kind]: data.extend(p)
    return ' '.join(map(str,data))

def main():
    candidates=[]
    selected=set(map(int,os.environ.get("SHADE_DESIGN_STAGES","").split(","))) if os.environ.get("SHADE_DESIGN_STAGES") else set(range(1,61))
    output=Path(os.environ.get("SHADE_DESIGN_OUTPUT","."))
    variants=int(sys.argv[1]) if len(sys.argv)>1 else 10
    for chapter,(region,names) in enumerate(chapters):
        for j,name in enumerate(names.split('|')):
            n=10*chapter+j+1
            if n not in selected: continue
            required=[2,3,3,4,4,5][chapter]
            offered=[4,5,5,6,6,6][chapter]
            base=list(map(int,mixes[chapter].split()[j]))
            # Inventory is a fixed stage-specific selection, extra towers
            # come from the complementary behaviors in the existing set.
            alt=[i for i in range(6) if i not in base]
            random.Random(31000+n).shuffle(alt)
            inventory=(base+alt)[:offered]
            for variant in range(variants):
                c=make_candidate(n,chapter,j,variant,inventory,required)
                if c:
                    c.update(name=name,chapter=chapter,j=j)
                    candidates.append(c)
        print('Drafted',region,flush=True)
    with tempfile.TemporaryDirectory() as tmp:
        executable=Path(tmp)/'design-sim'
        subprocess.run(['g++','-std=c++17','-O3','Tools/DesignSim.cpp','-o',str(executable)],check=True)
        result=subprocess.run([str(executable)],input='\n'.join(map(encode,candidates)),text=True,capture_output=True,check=True)
    lookup={(c['stage'],c['id']):c for c in candidates}
    ranked={}
    for line in result.stdout.splitlines():
        fields=line.split()
        if len(fields)<10:continue
        stage,variant=map(int,fields[:2]); c=lookup[stage,variant]
        best,worst,low,high=map(float,fields[2:6])
        wins,total,empty,types=map(int,fields[6:10])
        count=len(c['inventory'])
        placement=list(map(int,fields[10:10+count*2:2]))
        settings=list(map(int,fields[11:10+count*2:2]))
        by_empty=list(map(int,fields[10+2*count:]))
        if best<18 or wins<2 or empty.bit_count()<2 or types.bit_count()<=c["required"]:continue
        # Reward multiple viable alternatives, real costly failures, and
        # healthy but imperfect wins. Earlier stages are forgiving.
        target_hp=90-8*c['chapter']-c['j']*.8
        fraction=wins/total
        score=(min(100-best,65)*.5 - abs(best-target_hp)*1.5
                - abs(fraction-(.72-.065*c['chapter']))*45
                + min(high-low,160)*.12 + empty.bit_count()*6 + types.bit_count()*3
                + (18 if worst==0 else -worst*.3))
        c.update(best=best,worst=worst,low=low,high=high,wins=wins,total=total,
                 empty=empty,types=types,placement=placement,settings=settings,by_empty=by_empty,score=score)
        ranked.setdefault(stage,[]).append(c)
    boards=[];routes=[]; chosen=[]; guide=['# TiltShade campaign design','',
        'Each level requires a subset of its offered lighthouses and has exactly one more foundation than required lights. All upgrades remain optional. Each draft is evaluated with the game physics and wall-clipped light damage. The simulator enumerates distinct tower/foundation combinations on a reference tilt route, estimates damage at 30 Hz, and verifies the best setup, the poorest estimated setup with optimized headings and the best setup for every viable spare foundation and offered tower through the real 120 Hz simulation. Other routes and player movement can produce different results.','',
        'Up to ten candidate layouts were evaluated for every stage in the final design pass, following an earlier full-campaign prototype. Crosswise precincts alternate with staggered vertical gates. Winning candidates are selected for tradeoffs, viable alternatives, route shape and progressive difficulty. The reported outcomes below are simulator results, not guarantees for human play.']
    for chapter,(region,names) in enumerate(chapters):
        guide+=['',f'## {region}','','| Stage | Layout brief | Required / offered | Sentinel | Offered lights | Best / poor HP | Viable loadouts* | Validated empty pad options |','|---|---|---:|---|---|---:|---:|---:|']
        for j,name in enumerate(names.split('|')):
            stage=chapter*10+j
            if stage+1 not in selected: continue
            if stage not in ranked: raise ValueError(f'Stage {stage+1}: no viable draft')
            if variants==10 and not os.environ.get("SHADE_RESELECT"):
                c=next((c for c in ranked[stage] if c['id']==SELECTED_DRAFTS[stage]),None)
                if c is None: raise ValueError(f'Stage {stage+1}: curated draft no longer passes')
            else:
                c=max(ranked[stage],key=lambda c:c['score'])
            chosen.append(c)
            heading=['E','SE','S','SW','W','NW','N','NE'][c['heading']]
            inventory=c['inventory']; required=c['required']
            types=','.join('Tower::'+towers[i] for i in inventory)
            boards.append('    {{'+types+'},\n     '+values(c['walls'])+',\n     "'+name+'",'+str(len(inventory))+','+values(c['pads'])+','+str(c['heading'])+','+str(required)+'},')
            routes.append('    {'+values(c['route'])+','+'{'+','.join(map(str,c['placement']))+'},'+'{'+','.join(map(str,c['settings']))+'}},')
            guide.append(f"| {stage+1:02} · {name} | {briefs[j][0]} | {required} / {len(inventory)} | {heading if 0 in inventory else '—'} | {', '.join(towers[i] for i in inventory)} | {c['best']:.1f} / {c['worst']:.1f} | {c['wins']}/{c['total']} | {c['empty'].bit_count()}/{required+1} |")
            print(stage+1,name,c['id'],f"HP {c['best']:.1f}/{c['worst']:.1f}, viable {c['wins']}/{c['total']}, empty choices {c['empty'].bit_count()}",flush=True)
    if len(chosen)==60:
        total=sum(c['total'] for c in chosen); viable=sum(c['wins'] for c in chosen)
        bad=sum(c['worst']==0 for c in chosen); minhp=min(c['best'] for c in chosen)
        every_empty=all(c['empty'].bit_count()==c['required']+1 for c in chosen)
        every_type=all(c['types'].bit_count()==len(c['inventory']) for c in chosen)
        if every_empty and every_type:
            guide[6:6]=[f"**Final verification:** {total:,} distinct tower/foundation assignments scored across the selected maps. {viable:,} estimated viable on the reference route; every map has a verified no-upgrade solution for each possible empty foundation and every offered light. The poorest tested optimized setup fails on {bad} maps. All 60 reference solutions reach the exit with at least {math.floor(minhp*10)/10:.1f} HP.",'']
    guide+=['','*Estimated along the reference route with available light adjustments; different tilt and routes change survivability.','',
        'Foundations are not all equivalent. The player must decide which light to leave behind and which foundation to leave empty. Drag placed lights back to the inventory to revise the setup.']
    for filename,lines in [('Source/TiltShade/Campaign.inl',boards),('Tests/Routes.inl',routes),('Campaign.md',guide)]:
        destination=output/filename
        destination.parent.mkdir(parents=True,exist_ok=True)
        destination.write_text('\n'.join(lines)+'\n')
    if len(selected)==60:
        from needle_design import main as needle_pass
        needle_pass(output)
        from maze_refine import main as refine_pass
        refine_pass(output)

if __name__=='__main__': main()
