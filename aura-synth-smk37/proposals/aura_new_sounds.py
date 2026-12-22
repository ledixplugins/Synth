# SPDX-License-Identifier: GPL-3.0-only
# AURA Keys: eight candidate patches, written from scratch, waiting for the owner's approval. NOT in the firmware.
# Run it only in a copy of this folder: it overwrites slots 0-7 of tools/synth_library.json, to render them with new_demos.mjs.
import json,pathlib,sys
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/'tools'))
from gen_synth_presets import Bank,o,osc_off,co,A,ms,CATLET,st_pit
b=Bank()
b.add("WARM CHOIR","pad",(o("8","PW",72),o("8","SAW",60,8),o("4","TRI",45,-6)),cutoff=820,emph=2.0,cntr=co(.8),kbd=70,fenv=(700,1500,90),env=(520,900,112,1100),vib=7,lfo=(4.6,"SIN",900,"OFF"),poly=True,send=(0,75,0,66),rv=("HALL",88,70),ch=("MULTI",72,.4),pat=5)
b.add("WORSHIP PAD","pad",(o("16","TRI",80),o("8","SAW",62,-7),o("8","SAW",62,7)),cutoff=640,emph=1.6,cntr=co(1.0),kbd=60,fenv=(1200,2400,95),env=(800,1200,118,1900),poly=True,send=(0,60,25,85),rv=("CLOUD",96,66),dl=("DIGITAL",500,35),ch=("STEREO",70,.3),pat=5)
b.add("SILVER STR","pad",(o("8","SAW",74,-9),o("8","SAW",74,9),o("4","SAW",44)),cutoff=1500,emph=1.8,cntr=co(.4),kbd=80,fenv=(300,900,100),env=(230,700,114,620),vib=9,lfo=(5.1,"SIN",700,"OFF"),poly=True,send=(0,82,0,52),rv=("HALL",74,82),ch=("JUNO",86,.5),pat=5)
b.add("SOFT EP","keys",(o("8","SIN",112),o("4","SIN",52),o("2","SIN",26)),cutoff=1700,emph=1.0,cntr=co(1.2),kbd=90,fenv=(0,340,15),env=(2,1700,14,260),poly=True,trem=10,lfo=(4.2,"SIN",0,"OFF"),send=(0,58,0,34),rv=("PLATE",52,80),ch=("STEREO",66,.7),pat=6)
b.add("CHURCH ORG","keys",(o("16","SIN",96),o("8","SIN",104),o("4","SIN",74)),cutoff=3200,emph=0,cntr=0,kbd=100,fenv=(0,100,127),env=(8,100,127,110),poly=True,lfo=(6.2,"SIN",0,"OFF"),pit=st_pit(.08),send=(8,66,0,56),rv=("HALL",70,74),ch=("STEREO",74,5.6),pat=6)
b.add("GLASS PLUCK","pluck",(o("8","TRI",127),o("4","TRI",100,5),o("4","SQR",56,-5)),cutoff=980,emph=2.6,cntr=co(2.6),kbd=100,fenv=(0,260,0),env=(1,520,0,420),poly=True,send=(0,36,58,52),rv=("PLATE",66,96),dl=("DIGITAL",375,46),ch=("STEREO",56,.5),pat=6)
b.add("PRAISE LEAD","lead",(o("8","SAW",92,-6),o("8","SAW",92,6),o("4","SQR",36)),cutoff=1500,emph=2.6,cntr=co(1.3),kbd=90,fenv=(6,520,70),env=(8,320,116,260),vib=16,mosc=True,lfo=(5.2,"SIN",550,"OFF"),glide=55,send=(28,46,52,44),rv=("HALL",62,82),dl=("ANALOG",375,42),ch=("JUNO",60,.5),dr=("SOFT",72,64),pat=4)
b.add("SKY ARP","pluck",(o("8","SAW",122,-7),o("8","SQR",108,7),o("4","TRI",90)),cutoff=900,emph=3.0,cntr=co(2.4),kbd=90,fenv=(0,210,12),env=(1,280,20,190),poly=True,send=(0,48,66,52),rv=("PLATE",64,90),dl=("DIGITAL",375,54),ch=("STEREO",60,.4),arp=A("UP","1/16",2,.5),arp_on=True,pat=13)
p=pathlib.Path(__file__).resolve().parents[1]/'tools'/'synth_library.json';L=json.loads(p.read_text())
for i,x in enumerate(b.p):
    L[i]=dict(slot=i,name=x['name'],stamp=x['name'],cat=CATLET[x['cat']],pat=x['pat'],g=x['g'],e=x['e'],amp=x['amp'],fenv=0,mono=0 if x['poly'] else 1,fx=x['send'],arp=x['arp'],lfo=x['lfo'],fxg=x['fxg'],level={'GLASS PLUCK':127,'SKY ARP':127,'PRAISE LEAD':122,'WARM CHOIR':114,'SOFT EP':112,'CHURCH ORG':96}.get(x['name'],108),mod=x['mod'],oct=x['oct'],ps=[0,0,x['e'][4]&127,x['amp'][3]&127,0])
p.write_text(json.dumps(L))
