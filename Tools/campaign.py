"""Bake deterministic boards and reference paths. Run from the repository root."""
import random
import math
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

boards=[]
routes=[]
guide=['# TILTSHADE campaign','', 'Every maze uses a 12 × 6 grid. Three staggered open passages connect the maze. Walls are solid; place a ramp or pipe at any suitable wall or clear floor for optional shortcuts. Every Sentinel heading is fixed using the level’s intended foundation, reference route and walls.']
seen=set()
for chapter,(region,names) in enumerate(chapters):
    guide+=['',f'## {region}', '', '| Stage | Inventory | Fixed Sentinel heading |','| --- | --- | --- |']
    for j,name in enumerate(names.split('|')):
        n=10*chapter+j+1
        inventory=[towers[int(i)] for i in mixes[chapter].split()[j]]

        rng=random.Random(26000+n)
        for attempt in range(4000):
            columns = [rng.randrange(1,4), rng.randrange(4,7), rng.randrange(7,11)]
            gaps = [rng.randrange(4,6), rng.randrange(0,2), rng.randrange(3,6)]
            if n % 2 == 0:
                gaps = [HEIGHT-1-y for y in gaps]
            blocked = [((x,y),(x+1,y)) for x,gap in zip(columns,gaps)
                       for y in range(HEIGHT) if y != gap]
            candidates = [edge for edge in edges if edge not in blocked
                          and edge not in [((x,y),(x+1,y)) for x,y in zip(columns,gaps)]]
            # Each district gives the staggered streets a distinct plan: bent walls,
            # enclosed courts with one exit, or offset horizontal side alleys.
            motifs=[]
            for k,x in enumerate(columns):
                side=1 if (j+k)%2 else -1
                row=max(1,min(5,gaps[k]+(1 if j%2 else -1)))
                if (chapter+j)%3==0:
                    arms=[(x+side*i,row) for i in range(2)]
                elif (chapter+j)%3==1:
                    arms=[(x+side*i,row) for i in range(3)] + [(x+side*i,row+side) for i in range(2)]
                else:
                    arms=[(x+side*(i+1),row) for i in range(3)]
                motifs.extend(((u,v-1),(u,v)) for u,v in arms if 0<=u<WIDTH and 1<=v<HEIGHT)
            motifs=[e for e in dict.fromkeys(motifs) if e in candidates]
            blocked += motifs
            pool=[e for e in candidates if e not in motifs]
            blocked += rng.sample(pool, max(0,11+chapter*3+j%3-len(motifs)))
            route=path(set(blocked))
            if route and 23+chapter <= len(route) <= 37+chapter and tuple(route) not in seen: break
        else: raise ValueError(n)
        seen.add(tuple(route))
        walls=[]
        for (x,y),(u,v) in blocked:
            walls.append((100*u-8,100*y,16,100) if x!=u else (100*x,100*v-8,100,16))
        off=[c for c in cells if c not in route]
        rng.shuffle(off)
        blocked_set=set(blocked)
        def safety(cell):
            shielding=sum(tuple(sorted((cell,near))) in blocked_set for near in neighbors[cell])
            distance=min(sum(abs(a-b) for a,b in zip(cell,target)) for target in route)
            return min(distance,4)*3+shielding*2
        safe_pads=sorted(off,key=safety,reverse=True)[:len(inventory)]
        sentinel_heading=0
        if 'Sentinel' in inventory:
            route_samples=[]
            for a,b in zip(route,route[1:]):
                x,y=point(a)
                u,v=point(b)
                route_samples.extend((x+(u-x)*t/10,y+(v-y)*t/10) for t in range(10))
            def visible(origin,target):
                dx,dy=(t-o for o,t in zip(origin,target))
                for x,y,w,h in walls:
                    lo,hi=0,1
                    for o,d,l,s in zip(origin,(dx,dy),(x,y),(w,h)):
                        if not d:
                            if not l <= o <= l+s: break
                            continue
                        a,b=sorted(((l-o)/d,(l+s-o)/d))
                        lo,hi=max(lo,a),min(hi,b)
                        if lo>hi: break
                    else: return False
                return True
            exposure_target=3+chapter
            best=None
            for cell in off:
                if cell not in safe_pads:
                    if min(sum(abs(a-b) for a,b in zip(cell,target)) for target in route)>3:
                        continue
                origin=point(cell)
                directions=[]
                for x,y in route_samples:
                    dx,dy=x-origin[0],y-origin[1]
                    if math.hypot(dx,dy)<=255*(1+.02*chapter) and visible(origin,(x,y)):
                        directions.append(math.atan2(dy,dx))
                for heading in range(8):
                    hits=sum(math.cos(angle-heading*math.pi/4)>=math.cos(math.pi/8) for angle in directions)
                    if hits==0 or hits>18: continue
                    score=(abs(hits-exposure_target),-safety(cell))
                    if best is None or score<best[0]:
                        best=(score,cell,heading)
            if best is None:
                raise ValueError(f'Stage {n} has no suitable Sentinel exposure')
            _,sentinel_pad,sentinel_heading=best
            safe_pads=[c for c in safe_pads if c!=sentinel_pad][:len(inventory)-1]
            safe_pads.insert(inventory.index('Sentinel'),sentinel_pad)
        pads=safe_pads+rng.sample(route[1:-1],4)
        heading_names=['E','SE','S','SW','W','NW','N','NE']
        heading_label=heading_names[sentinel_heading] if 'Sentinel' in inventory else '—'
        guide.append(f'| {n:02} · {name} | {", ".join(inventory)} | {heading_label} |')
        types=','.join('Tower::'+t for t in inventory)
        boards.append('    {{'+types+'},\n     '+values(walls)+',\n     "'+name+'",'+str(len(inventory))+','+values(map(point,pads))+','+str(sentinel_heading)+'},')
        routes.append('    {'+values(map(point,route))+'},')
for filename,lines in [('Source/TiltShade/Campaign.inl',boards),('Tests/Routes.inl',routes),('Campaign.md',guide)]:
    Path(filename).write_text('\n'.join(lines)+'\n')
