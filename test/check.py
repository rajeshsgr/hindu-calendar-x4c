import swisseph as s, subprocess, collections
s.set_sid_mode(s.SIDM_LAHIRI); F=s.FLG_MOSEPH; SF=F|s.FLG_SIDEREAL
L=lambda j,b:s.calc_ut(j,b,SF)[0][0]
A={3:lambda j:((L(j,1)-L(j,0))%360,12),5:lambda j:(L(j,1),360/27),7:lambda j:((L(j,1)+L(j,0))%360,360/27),9:lambda j:((L(j,1)-L(j,0))%360,6)}
for name,tz,la,lo in [("Chicago","America/Chicago",41.88,-87.63),("Delhi","Asia/Kolkata",28.61,77.21),("London","Europe/London",51.5,-.13),("Sydney","Australia/Sydney",-33.87,151.21)]:
    rows=[r.split('|') for r in subprocess.check_output(["/tmp/eng",tz,str(la),str(lo),"2026","1","1","1461"],text=True).splitlines()]
    worst=collections.defaultdict(float); mism=0
    for r in rows:
        rise,set_=float(r[1]),float(r[2])
        for t,k in ((rise,s.CALC_RISE),(set_,s.CALC_SET)):
            e=s.rise_trans(t-.4,0,k,(lo,la,0),0,0,F)[1][0]; worst['sun']=max(worst['sun'],abs(e-t)*1440)
        for i,f in A.items():
            v,w=f(rise)
            if int(v/w)+1!=int(r[i]): mism+=1
            v,w=f(float(r[i+1])); off=(v/w)-round(v/w); rate={3:12.19,5:13.18,7:14.16,9:12.19}[i]
            worst[i]=max(worst[i],abs(off*w/rate*1440))
    print(name,len(rows),"days; name mismatches",mism,"; worst minutes",{k:round(v,2) for k,v in worst.items()})
