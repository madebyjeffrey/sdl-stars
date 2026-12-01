#!/usr/bin/env python3
"""Compare declarative RDL math with current extracted C++ arithmetic bodies.

The oracle uses small logical structs, not disk layouts or the full application.
It is current-source arithmetic evidence, not a linked-game refinement proof.
No source extraction is written into production and no dependencies are fetched.
"""

import argparse
from copy import deepcopy
import hashlib
import json
from pathlib import Path
import random
import re
import shutil
import subprocess
import tempfile

from rdl_math import Runtime


ROOT = Path(__file__).resolve().parents[1]
ENTRY = ROOT / "docs/rdl-draft/race/race.rdl"


def Function(text, name):
    match = re.search(r"(?m)^(?:std::\w+|void|int)\s+(?:win32::)?" + name + r"\([^;]*?\)\s*\{", text)
    if not match:
        raise ValueError("missing source function " + name)
    start = match.start()
    depth, i = 1, match.end()
    while depth:
        if text[i] == "{": depth += 1
        if text[i] == "}": depth -= 1
        i += 1
    return text[start:i]


def OracleSource():
    race = (ROOT / "src/core/race.cpp").read_text()
    planet = (ROOT / "src/core/planet.cpp").read_text()
    ui = (ROOT / "src/ui/raceui.cpp").read_text()
    creation = (ROOT / "src/core/create.cpp").read_text()
    utilgen = (ROOT / "src/core/utilgen.cpp").read_text()
    services = (ROOT / "compat/win32/src/services.cpp").read_text()
    enums = (ROOT / "src/core/enums.h").read_text()
    prefix = r'''
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string>
#define LOWORD(x) static_cast<std::uint16_t>(x)
#define StarsMax(a,b) ((a)>(b)?(a):(b))
using BOOL = int;
constexpr std::int8_t envImmune = -1;
struct PLAYER { std::int8_t rgEnvVar[3]{},rgEnvVarMin[3]{},rgEnvVarMax[3]{},pctIdealGrowth{},rgAttr[16]{}; std::uint32_t grbitAttr{}; bool fHacker{},fAi{}; std::int16_t lvlAi{}; };
struct PLANET { std::int8_t rgEnvVar[3]{}; std::int32_t rgwtMin[5]{}; std::uint8_t rgMinConc[3]{}; std::uint32_t cMines:12=0,cFactories:12=0,cDefenses:12=0; };
struct APPSESSION { struct { PLAYER rgplr[16],vplr; PLANET *lpPlanets; } state; };
'''
    for name in ("RaceStat", "RaceAttribute", "RaceGrbit", "AiLevel"):
        prefix += re.search(r"enum " + name + r"[^}]+};", enums).group() + "\n"
    for name in ("rgRacePrimaryTrait", "rgRaceAdvDisPts", "rgRaceDisEnvPts", "rgRaceStatMax", "rgRaceStatMin"):
        prefix += re.search(r"(?:std::int16_t|char)\s+" + name + r"\[\d+\]\s*=\s*\{[^}]+};", race).group() + "\n"
    prefix += r'''
std::int16_t GetRaceStat(PLAYER*,RaceStat);
std::int16_t GetRaceGrbit(PLAYER*,RaceGrbit);
std::int16_t PctPlanetDesirability(APPSESSION&,PLANET*,std::int16_t);
std::int32_t LInnateRaceHabitability(APPSESSION&,PLAYER*);
struct RACEQUERY { decltype(&GetRaceStat) pfnStat=GetRaceStat; decltype(&GetRaceGrbit) pfnGrbit=GetRaceGrbit; };
const RACEQUERY &RaceQueryIO() { static RACEQUERY value; return value; }
struct PLANETQUERY { decltype(&PctPlanetDesirability) pfnDesirability=PctPlanetDesirability; };
const PLANETQUERY &PlanetQueryIO() { static PLANETQUERY value; return value; }
'''
    for name in ("GetRaceStat", "GetRaceGrbit", "BoundsCheckPlayer", "CAdvantagePoints", "LInnateRaceHabitability"):
        prefix += Function(race, name) + "\n"
    prefix += Function(planet, "PctPlanetDesirability") + "\n"
    prefix += Function(utilgen, "LSaltFromSz") + "\n"
    prefix += Function(services, "MulDiv").replace("int win32::MulDiv(","int OracleMulDiv(") + "\n"
    # Exact scalar slices from UI bodies. The original drawing/event work is
    # intentionally absent; these are arithmetic witnesses, not UI coverage.
    start=ui.index("        l = 1;",ui.index("void DrawRace2("))
    end=ui.index("        if (iStore != app.lpui->viStore)",start)
    prefix += "void Coverage(PLAYER race) { APPSESSION app{};app.state.vplr=race; std::int32_t l,l2;std::int16_t i,iStore;\n"+ui[start:end]+"\nstd::cout<<l<<' '<<l2<<' '<<iStore; }\n"
    start=planet.index("    d = std::abs(iGravity - 50);",planet.index("PszCalcGravity(APPSESSION"))
    end=planet.index("    CchSprintf",start)
    prefix += "int Gravity(std::int16_t iGravity) {std::int16_t d,iVal;\n"+planet[start:end]+"\nreturn iVal;}\n"
    temp=re.search(r'CchSprintf\(app.state.szWork, "%dºC", ([^;]+)\);',planet).group(1)
    prefix += "int Temperature(std::int16_t iVar){return "+temp+";}\n"
    start=ui.index("            iMin = app.state.vplr.rgEnvVarMin[i] - (dWidth - dShift);")
    end=ui.index("            if (app.state.vplr.rgEnvVarMin[i] != iMin",start)
    prefix += "void Resize(PLAYER race,std::int16_t dWidth,std::int16_t dShift){APPSESSION app{};app.state.vplr=race;std::int16_t i=0,dx;std::int8_t iMin,iMax;\n"+ui[start:end]+"\nstd::cout<<int(iMin)<<' '<<int(iMax);}\n"
    start=ui.index("            iMin = app.state.vplr.pctIdealGrowth + dShift;")
    end=ui.index("            if (iMin != app.state.vplr.pctIdealGrowth)",start)
    prefix += "int Growth(PLAYER race,std::int16_t dShift){APPSESSION app{};app.state.vplr=race;std::int8_t iMin;\n"+ui[start:end]+"\nreturn iMin;}\n"
    start=ui.index("            if (pt.x < app.lpui->vrgrcRCW[irc].left)",ui.index("std::int16_t FTrackRaceDlg2("))
    end=ui.index("                DrawRace2(app, hwnd, nullptr, 1 << i);",start)
    drag=ui[start:end].replace("app.lpui->vrgrcRCW[irc].left","left").replace("app.lpui->vrgrcRCW[irc].right","right").replace("win32::MulDiv(","OracleMulDiv(")
    prefix += "void Drag(PLAYER race,std::int16_t dWidth,std::int16_t x,std::int32_t left,std::int32_t right){APPSESSION app{};app.state.vplr=race;std::int16_t i=0,dShift;struct{std::int16_t x;}pt{x};\n"+drag+"\n}\nstd::cout<<int(app.state.vplr.rgEnvVarMin[0])<<' '<<int(app.state.vplr.rgEnvVar[0])<<' '<<int(app.state.vplr.rgEnvVarMax[0]);}\n"
    start=creation.index("            j = RaceQueryIO().pfnStat(&app.state.rgplr[i], rsUseLeftover);")
    end=creation.index("            app.state.rgplr[i].iPlayer = i;",start)
    prefix += "void Leftovers(PLAYER race,std::int16_t iT,PLANET planet){APPSESSION app{};app.state.rgplr[0]=race;app.state.lpPlanets=&planet;std::int16_t i=0,iMin=0,j,ktLeft,iLow;std::int32_t *pl;std::uint8_t *pb;\n"+creation[start:end]+"\nfor(int j=0;j<3;j++)std::cout<<planet.rgwtMin[j]<<' ';for(auto x:planet.rgMinConc)std::cout<<int(x)<<' ';std::cout<<planet.cMines<<' '<<planet.cFactories<<' '<<planet.cDefenses;}\n"
    return prefix + r'''
int main() {
    int mode;
    while (std::cin >> mode) {
        APPSESSION app{}; PLAYER race{}; int value; std::uint32_t flags;
        std::cin >> flags >> value; race.grbitAttr=flags; race.pctIdealGrowth=value;
        for(auto &x:race.rgEnvVarMin) {std::cin>>value;x=value;}
        for(auto &x:race.rgEnvVar) {std::cin>>value;x=value;}
        for(auto &x:race.rgEnvVarMax) {std::cin>>value;x=value;}
        for(auto &x:race.rgAttr) {std::cin>>value;x=value;}
        std::cin>>value;race.fHacker=value;
        if(mode==0) {
            auto points=CAdvantagePoints(app,&race);
            auto innate=LInnateRaceHabitability(app,&race);
            std::cout<<points<<' '<<innate<<' '<<race.fHacker<<' '<<int(race.pctIdealGrowth);
            for(auto x:race.rgEnvVarMin)std::cout<<' '<<int(x);
            for(auto x:race.rgEnvVar)std::cout<<' '<<int(x);
            for(auto x:race.rgEnvVarMax)std::cout<<' '<<int(x);
            for(auto x:race.rgAttr)std::cout<<' '<<int(x);
        } else if(mode==1) {
            PLANET planet{}; for(auto &x:planet.rgEnvVar){std::cin>>value;x=value;}
            app.state.rgplr[0]=race;
            std::cout<<PctPlanetDesirability(app,&planet,0);
        } else if(mode==2) {
            std::cin>>value; Coverage(race);std::cout<<' '<<Gravity(value)<<' '<<Temperature(value);
        } else if(mode==3) {
            int width,shift;std::cin>>width>>shift;Resize(race,width,shift);
        } else if(mode==4) {
            std::cin>>value;std::cout<<Growth(race,value);
        } else if(mode==5) {
            int count;std::cin>>count;std::string bytes;
            for(int i=0;i<count;i++){std::cin>>value;bytes.push_back(char(value));}
            std::cout<<LSaltFromSz(bytes.c_str());
        } else if(mode==6) {
            int points,ai,tough;std::cin>>points>>ai>>tough;race.fAi=ai;race.lvlAi=tough?lvlAiTough:0;
            PLANET planet{};for(int j=0;j<3;j++)std::cin>>planet.rgwtMin[j];for(auto &x:planet.rgMinConc){std::cin>>value;x=value;}
            std::cin>>value;planet.cMines=value;std::cin>>value;planet.cFactories=value;std::cin>>value;planet.cDefenses=value;
            Leftovers(race,points,planet);
        } else if(mode==7) {
            std::int32_t a,b,c;std::cin>>a>>b>>c;std::cout<<OracleMulDiv(a,b,c);
        } else if(mode==8) {
            std::int16_t half,x;std::int32_t left,right;std::cin>>half>>x>>left>>right;Drag(race,half,x,left,right);
        }
        std::cout<<'\n';
    }
}
'''


def Cases(samples):
    base = json.loads((ENTRY.parent / "humanoid.json").read_text())
    races = [deepcopy(base)]
    golden=deepcopy(base);golden["rgEnvVarMin"]=[31,61,9];golden["rgEnvVar"]=[51,79,41];golden["rgEnvVarMax"]=[71,97,73];golden["pctIdealGrowth"]=10
    races.append(golden)
    for primary in range(10):
        for growth in range(1,21):
            r=deepcopy(base);r["rgAttr"][14]=primary;r["pctIdealGrowth"]=growth;races.append(r)
    for mask in range(8):
        for tt in (0,2):
            r=deepcopy(base);r["grbitAttr"]=tt
            for i in range(3):
                if mask & (1<<i):
                    for field in ("rgEnvVarMin","rgEnvVar","rgEnvVarMax"):r[field][i]=-1
            races.append(r)
    for bit in range(32):
        r=deepcopy(base);r["grbitAttr"]=1<<bit;races.append(r)
    for mask in (0x3fff,sum(1<<i for i in (0,1,2,3,5,6)),sum(1<<i for i in (4,7,8,9,10,11,12,13))):
        r=deepcopy(base);r['grbitAttr']=mask;races.append(r)
    for divisor in (7,8,9):
        for expensive in (4,5,6):
            r=deepcopy(base);r['rgAttr'][0]=divisor
            r['rgAttr'][8:14]=[0]*expensive+[1]*(6-expensive);races.append(r)
    for mask in (0,1<<29,1<<31,(1<<29)|(1<<31)):
        r=deepcopy(base);r['rgAttr'][14]=8;r['rgAttr'][8]=2;r['grbitAttr']=mask;races.append(r)
    for primary in (0,8,9):
        for immunity in (0,2,3):
            r=deepcopy(base);r['rgAttr'][14]=primary;r['rgAttr'][1]=15;r['rgAttr'][3]=25
            for i in range(immunity):
                for field in ('rgEnvVarMin','rgEnvVar','rgEnvVarMax'):r[field][i]=-1
            races.append(r)
    for research in range(3**6):
        r=deepcopy(base);value=research
        for i in range(8,14):r["rgAttr"][i]=value%3;value//=3
        # Research rules do not affect the expensive habitat integral.
        races.append(r)
    for i, low, high in ((0,7,25),(1,5,15),(2,5,25),(3,5,25),(4,5,25),(5,2,15),(6,5,25)):
        for value in range(low,high+1):
            r=deepcopy(base);r["rgAttr"][i]=value;races.append(r)
    for growth in (-128,-1,0,21,127):
        r=deepcopy(base);r["pctIdealGrowth"]=growth;races.append(r)
    r=deepcopy(base);r["rgAttr"]=[-128]*16;races.append(r)
    r=deepcopy(base);r["rgAttr"]=[127]*16;races.append(r)
    for lo, center, hi in ((-1,50,85),(-5,50,85),(15,0,127),(90,0,80),(0,127,1)):
        r=deepcopy(base);r["rgEnvVarMin"][0]=lo;r["rgEnvVar"][0]=center;r["rgEnvVarMax"][0]=hi;races.append(r)
    randomizer=random.Random(0x52444C)
    for _ in range(samples):
        r=deepcopy(base);r["pctIdealGrowth"]=randomizer.randint(1,20);r["grbitAttr"]=randomizer.getrandbits(32)
        for i in range(16):r["rgAttr"][i]=randomizer.randint([7,5,5,5,5,2,5,0,0,0,0,0,0,0,0,0][i],[25,15,25,25,25,15,25,6,2,2,2,2,2,2,9,0][i])
        for i in range(3):
            low=randomizer.randint(0,99);high=randomizer.randint(low+1,100)
            r["rgEnvVarMin"][i]=low;r["rgEnvVarMax"][i]=high;r["rgEnvVar"][i]=low+(high-low)//2
            if randomizer.randrange(5)==0:
                for field in ("rgEnvVarMin","rgEnvVar","rgEnvVarMax"):r[field][i]=-1
        races.append(r)
    # Deduplicate without changing first-occurrence order.
    return list({json.dumps(r,sort_keys=True):r for r in races}.values())


def Encode(race, mode=0, coordinates=()):
    values=[mode,race["grbitAttr"],race["pctIdealGrowth"],*race["rgEnvVarMin"],*race["rgEnvVar"],*race["rgEnvVarMax"],*race["rgAttr"],int(race["fHacker"]),*coordinates]
    return " ".join(map(str,values))


def Verify(samples):
    runtime=Runtime(ENTRY)
    cPrt,cProperties=CheckPrimaryTraits(runtime)
    races=Cases(samples)
    valid=[]
    for race in races:
        normalized=runtime.call("normalize_for_pricing",race)
        if runtime.call("numeric_domain",normalized):valid.append(race)
    source=OracleSource()
    compiler=shutil.which("clang++") or shutil.which("c++")
    if not compiler:raise ValueError("A C++20 compiler is required for the independent source oracle")
    with tempfile.TemporaryDirectory(prefix="stars-race-rdl-") as directory:
        path=Path(directory);(path/"oracle.cpp").write_text(source)
        result=subprocess.run([compiler,"-std=c++20","-O0","-ffp-contract=off","-fsigned-char",str(path/"oracle.cpp"),"-o",str(path/"oracle")],capture_output=True,text=True)
        if result.returncode:raise ValueError(result.stderr)
        text="\n".join(Encode(r) for r in valid)+"\n"
        result=subprocess.run([str(path/"oracle")],input=text,capture_output=True,text=True,check=True)
        results=result.stdout.splitlines()
        if len(results)!=len(valid):raise ValueError("oracle result count mismatch")
        for i,(race,line) in enumerate(zip(valid,results)):
            values=list(map(int,line.split()));assessment=runtime.call("assess_race",race)
            norm=assessment["normalized"]
            actual=[assessment["advantage_points"],assessment["innate_habitability"],int(norm["fHacker"]),norm["pctIdealGrowth"],*norm["rgEnvVarMin"],*norm["rgEnvVar"],*norm["rgEnvVarMax"],*norm["rgAttr"]]
            if actual!=values:
                raise ValueError(json.dumps({"case":i,"race":race,"rdl":actual,"source":values},indent=2))
            if i%128==0:print(f"Compared {i+1}/{len(valid)} complete race assessments",flush=True)
        normalized=[runtime.call("normalize_for_pricing",r) for r in valid[:24]]
        points=[[0,0,0],[100,100,100],[50,50,50],[15,85,50],[14,86,50]]
        cases=[(r,p) for r in normalized for p in points]
        result=subprocess.run([str(path/"oracle")],input="\n".join(Encode(r,1,p) for r,p in cases)+"\n",capture_output=True,text=True,check=True)
        for (r,p),line in zip(cases,result.stdout.splitlines()):
            if runtime.call("PctPlanetDesirability",r,p)!=int(line):raise ValueError("planet desirability difference")
        cSupplemental=Supplemental(runtime,path/"oracle",valid)
    return runtime, {"source_comparisons":len(valid),"desirability_comparisons":len(cases),
                     "source_hashes":{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in
                                      ("src/core/race.cpp","src/core/planet.cpp","src/ui/raceui.cpp",
                                       "src/core/create.cpp","src/core/utilgen.cpp","src/core/enums.h",
                                       "compat/win32/src/services.cpp","text/strings.txt","res/stars.rc")},
                     "supplemental_comparisons":cSupplemental,
                     "primary_racial_traits":cPrt,"object_property_checks":cProperties,
                     "oracle_sha256":hashlib.sha256(source.encode()).hexdigest(),
                     "rdl_hashes":{str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(runtime.files)},
                     "tool_hashes":{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ("tools/rdl_math.py","tools/check_race_rdl.py")},
                     "rdl_definitions":len(runtime.definitions),"rdl_files":len(runtime.files)}


def CheckPrimaryTraits(runtime):
    registry=runtime.constant('rgPrimaryRacialTraits')
    names=[name for name,typename in runtime.types.items()
           if typename=='PrimaryRacialTrait' and runtime.definitions[name][0] is None]
    assert len(names)==len(registry)==10
    native=(ROOT/'src/core/race.cpp').read_text()
    costs=[int(x.strip()) for x in re.search(r'rgRacePrimaryTrait\[10\]\s*=\s*\{([^}]+)\}',native)[1].split(',')]
    text={}
    for line in (ROOT/'text/strings.txt').read_text().splitlines():
        match=re.match(r'0x([0-9a-fA-F]+)\s+(\w+)\s+(".*")$',line)
        if match and 0x114<=int(match[1],16)<=0x131:
            text[int(match[1],16)]=(match[2],json.loads(match[3]))
    controls=('HYPER_EXPANSION|SUPER_STEALTH|WAR_MONGER|CLAIM_ADJUSTER|INNER_STRENGTH|SPACE_DEMOLITION|'
              'PACKET_PHYSICS|INTERSTELLAR_TRAVELER|ALTERNATE_REALITY|JACK_OF_ALL_TRADES')
    labels=re.findall(r'CONTROL "([^"]+)", IDC_RACE_(?:'+controls+r'),',(ROOT/'res/stars.rc').read_text())
    assert len(labels)==10
    for i,(name,prt) in enumerate(zip(names,registry)):
        assert re.fullmatch(r'prt[A-Z][A-Za-z0-9]*',name)
        assert prt==runtime.constant(name) and prt['native_id']==i
        assert prt['name']==labels[i] and prt['point_cost']==costs[i]
        ids,descriptions=zip(*(text[0x114+3*i+j] for j in range(3)))
        assert prt['description_ids']==list(ids) and prt['description']==''.join(descriptions)
        assert prt['description'].strip() and prt['abbreviation']
        fields={field:typename for typename,field,_ in runtime.definitions[name][1][1]}
        assert fields['name']==fields['description']=='String'
    cChecks=0
    with tempfile.TemporaryDirectory(prefix='stars-prt-rdl-') as directory:
        path=Path(directory)
        example='''PrimaryRacialTrait prtProbe {
String name = "Probe";
String description = "A property-extension witness.";
I32 derived_bonus = self.base_bonus * 2;
I32 base_bonus = 17;
I32 custom_bonus = self.derived_bonus + 3;
}
I32 use_property(PrimaryRacialTrait prt) = prt.custom_bonus;
'''
        (path/'probe.rdl').write_text(example)
        probe=Runtime(path/'probe.rdl')
        assert probe.call('use_property',probe.constant('prtProbe'))==37;cChecks+=1
        for body in ('I32 x = self.y; I32 y = self.x;', 'I32 x = self.absent;', 'I32 x = 1; I32 x = 2;', 'I32 x = self;'):
            (path/'invalid.rdl').write_text('PrimaryRacialTrait prtInvalid { '+body+' }')
            try: Runtime(path/'invalid.rdl')
            except ValueError: cChecks+=1
            else: raise ValueError('invalid property declaration accepted')
        for source in ENTRY.parent.glob('*.rdl'):shutil.copyfile(source,path/source.name)
        prt_path=path/'primary-racial-traits.rdl';original=prt_path.read_text()
        race=json.loads((ENTRY.parent/'humanoid.json').read_text());race['rgAttr'][14]=0
        base=runtime.call('assess_race',race)
        prt_path.write_text(original.replace('I32 point_cost = 40;','I32 point_cost = 43;',1))
        changed=Runtime(path/'race.rdl').call('assess_race',race)
        assert changed['internal_points']==base['internal_points']-3;cChecks+=1
        prt_path.write_text(original.replace('String name = "Hyper-Expansion";','String name = "Renamed Hyper-Expansion";',1))
        renamed=Runtime(path/'race.rdl').call('assess_race',race)
        assert renamed==base;cChecks+=1
    print(f'Checked {len(registry)} named PRTs and {cChecks} extensible-property cases',flush=True)
    return len(registry),cChecks


def Supplemental(runtime, oracle, races):
    requests=[]
    expected=[]
    base=races[0]
    # Distinct habitats exercise both density integration and immunity paths.
    display_races=list({json.dumps([r['rgEnvVarMin'],r['rgEnvVarMax']]):r for r in races}.values())
    for r in display_races:
        r=runtime.call("normalize_for_pricing",r)
        for coordinate in (0,9,10,25,49,50,75,89,90,100):
            coverage=runtime.call("habitability_display",r)
            requests.append(Encode(r,2,[coordinate]))
            expected.append([coverage["coverage"],coverage["denominator"],coverage["cache_key"],runtime.call("gravity_hundredths",coordinate),runtime.call("temperature_celsius",coordinate)])
    for low in (-128,0,1,9,19,20,49,50,80,90,99,100,127):
        for high in (-128,0,1,19,20,50,80,99,100,127):
            r=deepcopy(base);r["rgEnvVarMin"][0]=low;r["rgEnvVarMax"][0]=high
            for width,shift in ((0,-1),(0,1),(1,0),(-1,0)):
                for accelerated in (False,True):
                    factor=10 if accelerated else 1
                    requests.append(Encode(r,3,[width*factor,shift*factor]))
                    result=runtime.call("habitat_button",{ "minimum":low,"preferred":0,"maximum":high},width,shift,accelerated)
                    expected.append([result["minimum"],result["maximum"]])
    for growth in range(-128,128):
        r=deepcopy(base);r["pctIdealGrowth"]=growth
        for direction in (-1,1):
            for accelerated in (False,True):
                requests.append(Encode(r,4,[direction*(10 if accelerated else 1)]))
                expected.append([runtime.call("growth_step",growth,direction,accelerated)])
    passwords=[[],[1],[255],[195,169],list(b"password"),[128]*15,[255]*14+[1]]
    for first in range(1,256,7):passwords.append([first,255-first or 1,1])
    for password in passwords:
        requests.append(Encode(base,5,[len(password),*password]));expected.append([runtime.call("LSaltFromSz",password)])
    numbers=(-2147483648,-2147483647,-101,-3,-1,0,1,3,100,2147483647)
    for a in numbers:
        for b in numbers:
            for c in numbers:
                requests.append(Encode(base,7,[a,b,c]));expected.append([runtime.call('muldiv_nearest',a,b,c)])
    for half in (0,1,9,10,30,50):
        for left,right in ((10,110),(0,0),(100,0),(-40000,-39900),(39900,40000)):
            for x in (-32768,-100,0,10,50,100,110,32767):
                requests.append(Encode(base,8,[half,x,left,right]))
                result=runtime.call('habitat_drag',{'minimum':15,'preferred':50,'maximum':85},half,x,left,right)['axis']
                expected.append([result['minimum'],result['preferred'],result['maximum']])
    for primary in (0,8,9):
        for choice in range(7):
            for points in (0,1,2,3,5,10,49,50):
                for ai,tough in ((False,False),(True,False),(True,True)):
                    r=deepcopy(base);r["rgAttr"][14]=primary;r["rgAttr"][7]=choice
                    before={"minerals":[100,100,100],"concentrations":[255,254,255],"mines":4090,"factories":4090,"defenses":4090}
                    actual=runtime.call("apply_leftovers",before,r,points,ai,tough)
                    requests.append(Encode(r,6,[50 if ai else points,int(ai),int(tough),*before["minerals"],*before["concentrations"],before["mines"],before["factories"],before["defenses"]]))
                    expected.append([*actual["minerals"],*actual["concentrations"],actual["mines"],actual["factories"],actual["defenses"]])
    result=subprocess.run([str(oracle)],input="\n".join(requests)+"\n",capture_output=True,text=True,check=True)
    lines=result.stdout.splitlines()
    if len(lines)!=len(expected):raise ValueError("supplemental source result count")
    for i,(line,want) in enumerate(zip(lines,expected)):
        actual=list(map(int,line.split()))
        if actual!=want:raise ValueError(json.dumps({"supplemental_case":i,"input":requests[i],"source":actual,"rdl":want}))
    print(f"Compared {len(expected)} display/edit/credential/leftover source slices",flush=True)
    return len(expected)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--samples",type=int,default=64)
    parser.add_argument("--report",type=Path)
    args=parser.parse_args()
    runtime,report=Verify(args.samples)
    # Signed division is observable at Finish, not simply a negative raw total.
    assert [runtime.call("visible_points",x) for x in (-3,-2,-1,0,1,2,3)]==[-1,0,0,0,0,0,1]
    malformed=json.loads((ENTRY.parent/"humanoid.json").read_text());malformed["rgEnvVarMin"][0]=50;malformed["rgEnvVarMax"][0]=50
    assert not runtime.call("assess_race",malformed)["ok"]
    malformed["rgAttr"]=[]
    assert not runtime.call("assess_race",malformed)["ok"]
    assert not runtime.call("credential","a"*16)["ok"]
    assert not runtime.call("credential","a\0b")["ok"]
    assert runtime.call("credential","é")["salt"]==5307
    golden=runtime.call('assess_race',Cases(0)[1])
    assert golden['innate_habitability']==1470287 and golden['advantage_points']==541
    print(json.dumps(report,indent=2))
    if args.report:args.report.write_text(json.dumps(report,indent=2)+"\n")


if __name__=="__main__":main()
