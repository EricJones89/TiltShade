"""Bake deterministic boards and reference paths. Run from the repository root."""
import random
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
cells = [(x,y) for x in range(8) for y in range(4)]
edges = [(a,b) for a in cells for b in cells if a<b and sum(abs(i-j) for i,j in zip(a,b))==1]

def path(blocked):
    paths={(0,2):[(0,2)]}
    queue=[(0,2)]
    for a in queue:
        for u,v in edges:
            if (u,v) in blocked or a not in (u,v): continue
            b=v if a==u else u
            if b not in paths:
                paths[b]=paths[a]+[b]
                queue.append(b)
    return paths.get((7,0)) if len(paths)==32 else None

def point(cell):
    return tuple(i*100+50 for i in cell)

def values(items):
    return '{'+','.join('{'+','.join(map(str,item))+'}' for item in items)+'}'

boards=[]
routes=[]
guide=['# TILTSHADE campaign','', 'Every maze has four spare foundations. Optionally upgrade the four slow crossings with one fast ramp and one sheltered pipe. Each chapter stays on one floor.']
seen=set()
for chapter,(region,names) in enumerate(chapters):
    guide+=['',f'## {region}', '', '| Stage | Inventory |','| --- | --- |']
    for j,name in enumerate(names.split('|')):
        n=10*chapter+j+1
        inventory=[towers[int(i)] for i in mixes[chapter].split()[j]]
        guide.append(f'| {n:02} · {name} | {", ".join(inventory)} |')

        rng=random.Random(6000+n)
        for attempt in range(200000):
            blocked=rng.sample(edges,10+chapter*2+j%2)
            route=path(set(blocked))
            if route and len(route)==10+2*min(4,chapter) and tuple(route) not in seen: break
        else: raise ValueError(n)
        seen.add(tuple(route))
        # Close two passages on the reference route. Two other walls offer shortcuts.
        gates=rng.sample([tuple(sorted(pair)) for pair in zip(route[1:-2],route[2:-1])],2)
        sites=gates+rng.sample(blocked,2)
        rng.shuffle(sites)
        blocked.extend(gates)
        walls=[]
        for (x,y),(u,v) in blocked:
            walls.append((100*u-8,100*y,16,100) if x!=u else (100*x,100*v-8,100,16))
        off=[c for c in cells if c not in route]
        pads=rng.sample(off,len(inventory))+rng.sample([c for c in route[1:-1]],4)
        rng.shuffle(pads)
        sockets=[((x+u)*50+50,(y+v)*50+50,u-x,v-y) for (x,y),(u,v) in sites]
        types=','.join('Tower::'+t for t in inventory)
        boards.append('    {{'+types+'},\n     '+values(walls)+',\n     "'+name+'",'+str(len(inventory))+','+values(map(point,pads)) + ',\n     '+values(sockets)+'},')
        routes.append('    {'+str(sites.index(gates[0]))+','+str(sites.index(gates[1]))+','+values(map(point,route))+'},')
for filename,lines in [('Source/TiltShade/Campaign.inl',boards),('Tests/Routes.inl',routes),('Campaign.md',guide)]:
    Path(filename).write_text('\n'.join(lines)+'\n')
