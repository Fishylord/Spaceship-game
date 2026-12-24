"""Zones, doors, turret kinds, tubes and lamps of the Victory: writes layout.json and ship.json. Edit this, not those two.

    python -X utf8 data/ships/vsd_victory_1/zones.py

The example for other ships: copy it, then replace the numbers. Places are (right, up, fwd) in metres. The number after the three ranges of
a zone is the structure it should have, in thousands; most of it belongs in the core, so that the ship still looks whole halfway through a fight."""
import json, math, os, sys
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "..", "tools", "ship"))
from zonekit import Zones, at, faces, lamp, write

K = .394                                    # metres in a point of the reference picture, as in model.py
F = lambda q: (q - 1297) * K                # a place along the ship
zones = Zones(); z = zones.add

M=True
# the bow
z('bow_head',(-17,17),(-18,18),(425,455),13,'Forward sensors, navigation deflector, three medium turrets',armour=1.3,reinforced=faces('fwd','up','down',armour=1.4,damage=.65))
z('bow_ridge',(-92,92),(9,33),(245,425),13,'Crew of the bow turrets, sensors',armour=1.2,reinforced=faces('fwd','up'))
z('bow_keel',(-92,92),(-30,-7),(245,425),12,'Tanks, stores',armour=1.2,reinforced=faces('fwd','down'))
z('bow_trench',(0,92),(-7,9),(245,425),3.2,'Edge machinery, lookouts',M)
z('fore_ridge',(-60,60),(9,48),(104,245),17,'Quarters of the troops, gun crews',armour=1.1,reinforced=faces('fwd','up'))
z('fore_core',(-60,60),(-7,9),(144,245),14,'Armoury, water')
z('fore_keel',(-60,60),(-42,-7),(144,245),14,'Fuel for the bow thrusters, bow tractor beam',reinforced=faces('fwd','down'))
z('fore_deck',(60,150),(9,36),(104,245),4.5,'Workshops',M,reinforced=faces('fwd','up'))
z('fore_belly',(60,150),(-30,-7),(104,245),4.2,'Tanks, stores',M,reinforced=faces('fwd','down'))
z('trench_notch',(60,150),(-7,9),(104,245),3,'Open repair yard in the notch of the edge, tractor beams',M)
z('hangar',(-27,27),(-50,3),(40,144),9,'Main hangar: two squadrons, crane, fighter racks',damage=1.1)
z('hangar_wall',(27,60),(-44,-7),(40,144),4,'Pilots, fighter spares',M)
z('ridge_core',(-70,70),(3,50),(-47,104),34,'Gunnery, spine of the ship',strength=1.0)
z('prow_battery',(-15,15),(44,63),(-26,42),13,'Foremost heavy turret and its magazine',armour=1.2,reinforced=faces('fwd','up',armour=1.3,damage=.7))
z('shoulder_deck',(70,215),(9,42),(-47,104),5,'Crew quarters',M)
z('shoulder_core',(60,215),(-7,9),(-47,104),4,'Edge machinery, docking ports',M)
z('shoulder_belly',(60,215),(-40,-7),(-47,104),4.6,'Ventral quad turret, tanks',M)
z('mid_keel',(-60,60),(-58,3),(-47,40),17,'Hangar machinery, reactor feeds to the bow')
# the middle and the reactor
z('aft_core_upper_fore',(-90,90),(0,44),(-210,-47),22,'Weapons reactor',armour=1.1)
z('aft_core_upper_aft',(-90,90),(0,56),(-390,-210),21,'Hyperdrive, power lines',armour=1.1)
z('reactor_core',(-70,70),(-66,0),(-210,-47),24,'Mount of the main reactor',armour=1.2)
z('reactor_bulb',(-43,43),(-82,-66),(-200,-116),20,'Main reactor',armour=1.4,reinforced=faces('down','left','right','fwd','aft',armour=1.3,damage=.6))
z('aft_core_lower',(-70,70),(-90,0),(-390,-210),20,'Engine feeds, coolant',armour=1.1)
z('side_core',(90,196),(0,20),(-390,-138),6,'Capacitors of the great turrets',M)
z('aft_belly_fore',(70,180),(-62,0),(-210,-47),5.5,'Coolant, supplies',M)
z('aft_belly_aft',(70,180),(-76,0),(-390,-210),5.5,'Fuel',M)
z('outer_belly',(180,262),(-46,-13),(-390,-170),4,'Fuel, airlocks',M)
z('gun_deck',(118,196),(20,58),(-306,-138),7.5,'Three heavy turrets',M,armour=1.2)
z('outer_deck_fore',(118,205),(0,38),(-138,-47),4.4,'Turret control',M)
z('outer_deck_aft',(168,340),(8,46),(-421,-306),4,'Radiators, stores',M)
z('wing_root',(196,250),(8,36),(-306,-138),4.4,'Hinges and pumps of the hatches',M)
z('wing_upper_fore',(165,300),(7,30),(-170,-47),4,'Upper wing plate, missile guidance',M)
z('wing_upper_rear',(250,364),(7,30),(-379,-170),4,'Upper wing plate, missile guidance',M)
z('wing_lower_fore',(180,300),(-36,-13),(-170,-47),4,'Lower wing plate, missile guidance',M)
z('wing_lower_rear',(262,364),(-36,-13),(-379,-170),4,'Lower wing plate, missile guidance',M)
z('tubes_fore',(180,300),(-13,7),(-170,-47),4.5,'Eleven missile tubes, their pumps',M)
z('tubes_mid',(196,325),(-13,7),(-270,-170),5,'Sixteen missile tubes and their magazine',M)
z('tubes_aft',(230,364),(-13,7),(-380,-270),4.5,'Thirteen missile tubes',M)
# the terraces
z('low_deck_fore',(-118,118),(44,76),(-120,-16),60,'Troop decks, two heavy turrets',armour=1.1)
z('low_deck_mid',(-118,118),(44,80),(-250,-120),38,'Troop decks, workshops',armour=1.1)
z('low_deck_aft',(-118,118),(56,84),(-396,-250),32,'Crew, supplies',armour=1.1)
z('aft_house',(118,168),(46,84),(-396,-306),4.5,'Power for the great turrets',M)
z('mid_deck_fore',(-93,93),(76,94),(-215,-72),40,'Quad turrets, gun crews',armour=1.1)
z('mid_deck_aft',(-93,93),(84,104),(-396,-215),28,'Quad turrets, officers\' decks',armour=1.1)
z('top_deck',(-64,64),(88,108),(-204,-112),20,'Fleet command, planning rooms',armour=1.1)
z('upper_house',(-68,68),(92,136),(-326,-204),32,'Officers\' decks, computers, power for the tower',armour=1.1)
z('command_post',(-28,28),(108,140),(-204,-174),14,'Second bridge, gunnery command',reinforced=faces('fwd','up',armour=1.3,damage=.7))
# the tower
z('tower_back',(-29,29),(100,172),(-410,-374),24,'Lifts, cooling')
z('tower_neck',(-29,29),(104,148),(-374,-306),28,'Lifts and power lines to the bridge',armour=1.1)
z('head_neck',(-24,24),(136,150),(-313,-230),18,'Lifts to the bridge',armour=1.1)
z('bridge',(-30,30),(138,186),(-196,-164),24,'Command bridge',armour=.9,reinforced=faces('fwd','up','down','left','right',armour=1.4,damage=.5))
z('head_mid',(-35,35),(146,196),(-375,-196),24,'Command staff, scanners',armour=.9)
z('head_wing_fore',(35,85),(148,190),(-290,-180),10,'Command staff, sensors',M,armour=.8)
z('head_wing_aft',(35,85),(148,190),(-375,-290),10,'Communications',M,armour=.8)
z('dome',(41,83),(184,234),(-293,-250),10,'One shield generator dome',M,armour=.5,damage=1.2,material='transparisteel')
# the stern
z('stern_core_upper',(-85,85),(42,90),(-430,-390),12,'Backup reactor, pipes',armour=.9)
z('stern_core_lower',(-85,85),(-88,-42),(-430,-390),12,'Rear shield generator',armour=.9)
z('stern_deck',(85,178),(43,70),(-430,-390),3.5,'Radiators',M)
z('stern_belly',(85,178),(-66,-43),(-430,-390),3.5,'Radiators',M)
z('stern_link',(43,92),(-42,42),(-430,-385),5,'Fuel pumps',M,armour=.8)
z('stern_flank',(178,346),(-42,43),(-440,-390),4.5,'Manoeuvring thrusters, tractor beam',M)
z('engine_centre',(-43,43),(-43,43),(-450,-385),12,'Main engine',armour=.7)
z('engine_outer',(92,178),(-43,43),(-450,-385),9,'Main engine',M,armour=.7)
# doors
z('rack_door',(0,10.4),(-12,-10.5),(60,128),.8,'Fighter doors in the ceiling of the hangar',M,armour=.3)
_l=math.hypot(255,695); LONG=(-255/_l,695/_l); INN=(-LONG[1],LONG[0]); A0=(920*K,F(415)); G=lambda u,v:(A0[0]+LONG[0]*u+INN[0]*v,A0[1]+LONG[1]*u+INN[1]*v)
U0,U1,VH=35.6,248.4,69.
q=[G(u,v) for u in(U0,U1) for v in(0,VH)]; lo=[min(a[i] for a in q) for i in(0,1)]; hi=[max(a[i] for a in q) for i in(0,1)]
z('hatch_upper',(lo[0],hi[0]),(6.6,20),(lo[1],hi[1]),3.4,'Upper hatch of twenty columns of tubes, ten guidance antennae',M,armour=.9)
z('hatch_lower',(lo[0],hi[0]),(-24.6,-11),(lo[1],hi[1]),3.4,'Lower hatch, ten guidance antennae',M,armour=.9)
HULL=560000
L=dict(id='vsd_victory_1',name='Victory I Star Destroyer',page='docs/05-content/ships/star-wars/victory-star-destroyer.md',dimensions=dict(length_m=903,width_m=728,height_m=322),hull_structure=HULL,armour_mm=400,material='durasteel',
 shield=dict(facings=6,strength=170000,recharge_per_s=1150,delay_s=10,per_m2=2.4,without_projectors=.4,sides=dict(fore=1.15,aft=.8)),parts=dict(engine_hp=14000,gun_hp=1300))
six=['fore','aft','port','starboard','dorsal','ventral']
L['modules']=[dict(id='main_reactor',name='Main reactor',kind='reactor',zone='reactor_bulb',hp=36000,explodes=.3,blast_radius_m=200),dict(id='weapons_reactor',name='Weapons reactor',kind='reactor',zone='aft_core_upper_fore',hp=20000,explodes=.12,blast_radius_m=130),
 dict(id='dome_s',name='Starboard shield dome',kind='shield_projector',zone='dome_s',hp=6500,covers=six,boost=.3),dict(id='dome_p',name='Port shield dome',kind='shield_projector',zone='dome_p',hp=6500,covers=six,boost=.3),
 dict(id='rear_projector',name='Rear shield generator',kind='shield_projector',zone='stern_core_lower',hp=8000,covers=['aft','ventral'],boost=.25),dict(id='bridge',name='Command bridge',kind='bridge',zone='bridge',hp=6500),
 dict(id='magazine_s',name='Starboard missile magazine',kind='magazine',zone='tubes_mid_s',hp=9000,explodes=.12,blast_radius_m=110),dict(id='magazine_p',name='Port missile magazine',kind='magazine',zone='tubes_mid_p',hp=9000,explodes=.12,blast_radius_m=110)]
P=.150; ax=lambda s:[round(float(s*LONG[0]),5),0,round(float(LONG[1]),5)]
L['doors']=[dict(id='rack_s',hangar='tie_hangar',zone='rack_door_s',slide=at(10.2,0,0)),dict(id='rack_p',hangar='tie_hangar',zone='rack_door_p',slide=at(-10.2,0,0))]
SW=(13.5,24.)
for up,y,deg in(('upper',9+P*VH-1,SW[0]),('lower',-13.6-P*VH+1,SW[1])):
    for n,s in(('s',1),('p',-1)):
        g=G(0,VH); L['doors'].append(dict(id=f'hatch_{up}_{n}',tubes='tubes_'+n,zone=f'hatch_{up}_{n}',pivot=at(s*g[0],y,g[1]),axis=ax(s),swing_deg=s*deg*(-1 if up=='upper' else 1)))
L['zones']=zones.balance(HULL)
PXY=lambda l:[[round(h*K,1),round(F(p),1)] for p,h in l]; full=lambda h:h+[[-x,f] for x,f in reversed(h) if x]
W=lambda f:9.85+.3867*(450-f)
hull=[[0,450]]+PXY([(2440,25),(1922,217),(1887,178),(1572,295),(1560,352),(1185,490)])+[[262,-73.7],[362.5,-347.5],[round(W(F(395)),1),round(F(395),1)],[round(W(-421),1),-421]]
side=lambda l:[[round((700-y)*K,1),round(F(p),1)] for p,y in l]
L['outline']=dict(top=[full(hull),full(PXY([(1250,0),(1246,15),(1140,295),(505,295),(455,420),(297,420)])),full(PXY([(1110,0),(1105,15),(1000,230),(430,230),(395,170)])),full(PXY([(1000,0),(1000,55),(928,135),(745,135)])),full(PXY([(850,0),(850,68),(755,205),(355,205)])),{'circle':[61.9,-271.5,17.8]},{'circle':[-61.9,-271.5,17.8]}],
 side=[side([(2440,671),(229,484),(229,676),(2440,676)]),side([(2440,716),(229,721),(229,916),(2440,724)]),side([(1250,527),(1110,490),(1000,470),(1000,455),(790,425),(752,358),(520,358),(520,300),(345,268),(262,490),(297,450),(505,532),(1140,582)]),side([(850,215),(355,215),(355,290),(800,330),(850,345)]),{'circle':[213.4,-271.5,17.8]}])
T=lambda name,hp,w,t,t2,r,lo,hi:dict(name=name,hp=hp,weapon=w,turn_dps=t,turn_dps2=t2,raise_dps=r,lowest_deg=lo,highest_deg=hi)
L['turrets']=dict(light=T('Light twin turbolaser',800,'victory_light',85,200,70,-6,85),quad=T('Medium quad turbolaser',2200,'victory_quad',30,50,24,-5,80),twin=T('Medium twin turbolaser',1600,'victory_twin',40,70,32,-5,82),heavy=T('DBY-827 heavy turbolaser turret',5000,'victory_heavy',20,26,14,-5,75))

# ---- ship.json: engines, tubes, lamps, hangar

tubes=[];u=U1-3.4;MID=-2.3
for n in(2,6,6,6):
    for i in range(n): tubes+=[(u-9.9*(i+.5),MID+5.2),(u-9.9*(i+.5),MID-5.2)]
    u-=n*9.9+3.7
head=round(math.degrees(math.atan2(-INN[0],-INN[1])),2)
lamps=[lamp(0,-20,f,'#ffd596',60,5,.8,'hangar') for f in(56,82,108,134)]+[lamp(0,-3,f,'#dce8ff',36,3,.8,'hangar','tie_hangar') for f in(78,110)]+[lamp(0,3,453,'#ffe6c4',30,2,.3,'bow_head'),lamp(0,170,-158,'#b4d0ff',44,3,.6,'bridge'),lamp(0,120,-164,'#ffe6c4',44,3,.5,'command_post')]
for s,n in((1,'_s'),(-1,'_p')):
    for f,z_ in((400,'bow_trench'),(340,'bow_trench'),(280,'bow_trench'),(205,'trench_notch'),(160,'trench_notch'),(120,'trench_notch'),(60,'shoulder_core'),(0,'shoulder_core')): lamps.append(lamp(s*(W(f)+3-(12 if 'notch' in z_ else 0)),1,f,'#ffe6c4' if f%160 else '#b4d0ff',46,3,.5,z_+n))
    lamps+=[lamp(s*G(u,36)[0],-2,G(u,36)[1],'#ffe6c4',60,4,.55,t+n) for u,t in((215,'tubes_fore'),(140,'tubes_mid'),(66,'tubes_aft'))]
    lamps+=[lamp(s*125,48,-190,'#ffe6c4',46,3,.35,'gun_deck'+n),lamp(s*124,62,-60,'#ffe6c4',40,3,.4,'low_deck_fore'),lamp(s*62,60,-420,'#cfe2ff',70,5,.8,'stern_core_upper'),lamp(s*68,-20,-424,'#cfe2ff',64,5,.8,'stern_link'+n),lamp(s*230,0,-425,'#cfe2ff',64,5,.8,'stern_flank'+n),lamp(s*30,150,-330,'#ffe6c4',40,3,.45,'tower_neck')]
H=[dict(id='tie_hangar',name='Main hangar',zone='hangar',craft='tie_ln',service_s=30,count=24,most_out=12,launch_s=1.6,launch_mps=70,catch_m=240,most_m=40,at=at(0,-14,94),way='down',doors_s=8)]
J=dict(format_version=1,id='vsd_victory_1')
J['class']='capital'
J.update(name='Victory I Star Destroyer',layout='layout.json',provenance=[dict(paths=['**'],kind='estimate'),dict(paths=['engines.*.max_thrust_kn'],kind='tuned',note='13 million t x 5.5 m/s2 from three engines: a slow ship')],
 mass=dict(total_kg=13000000000,inertia='from_zones'),handling=dict(speed_limit_mps=100,pitch_dps=2.2,yaw_dps=3.0,roll_dps=2.8,time_to_turn_s=12,spool_s=3,velocity_gain=.2,accel_mps2=dict(fwd=5.5,rev=1.6,side=1.6,up=1.6,down=1.6),bank='flat',bank_strength=0,turn_build_s=7,thruster_turn_share=.1),
 torquers=dict(share_frac=.1),templates=dict(main=dict([('class','capital_engine'),('max_thrust_kn',24000000),('reverse_frac',.36),('gimbal_deg',3),('gimbal_dps',3),('nozzle_radius_m',40),('glow','#8cc8ff')]),rcs=dict([('class','capital_rcs'),('max_thrust_kn','auto'),('nozzles',['up','down','right','left'])])),
 engines=[dict(id='main_centre',use='main',at=at(0,0,-431)),dict(id='main_outer',use='main',at=at(135,0,-431),mirror=['right'])],
 thrusters=[dict(id='rcs_bow',use='rcs',at=at(24,0,390),mirror=['right']),dict(id='rcs_stern',use='rcs',at=at(300,0,-405),mirror=['right'])],
 tube_hatches=[dict(id='tubes_s',name='Starboard hatches',open_s=4),dict(id='tubes_p',name='Port hatches',open_s=4)],
 launchers=[dict(id=f'tube_{i//2+1:02d}_{"upper" if y>MID else "lower"}',weapon='assault_missile',rounds=1,restock_s=240,at=at(G(u,43)[0],y,G(u,43)[1]),mirror=['right'],heading_deg=head,hatch='tubes',hp=900) for i,(u,y) in enumerate(tubes)],lamps=lamps,hangars=H)

order = ["id", "name", "page", "dimensions", "hull_structure", "armour_mm", "material", "shield", "parts", "modules", "doors", "zones", "outline", "turrets"]
sys.exit(not write(HERE, {k: L[k] for k in order}, J))
