import swisseph as s,subprocess,datetime as D
from zoneinfo import ZoneInfo as Z
e=lambda j:(s.calc_ut(j,1,s.FLG_MOSEPH)[0][0]-s.calc_ut(j,0,s.FLG_MOSEPH)[0][0])%360/12
for n,tz,la,lo in [("Chicago","America/Chicago",41.88,-87.63),("Metairie","America/Chicago",29.9941,-90.1788),("Delhi","Asia/Kolkata",28.61,77.21),("London","Europe/London",51.5,-.13),("Sydney","Australia/Sydney",-33.87,151.21)]:
    got=dict(x.split() for x in subprocess.check_output(['/tmp/ek',tz,str(la),str(lo)],text=True).splitlines())
    rise=[];d0=D.date(2026,1,1)
    for i in range(1462):
        d=d0+D.timedelta(i);m=D.datetime(d.year,d.month,d.day,tzinfo=Z(tz)).timestamp()/86400+2440587.5
        rise.append(e(s.rise_trans(m,0,1,(lo,la,0),0,0,s.FLG_MOSEPH)[1][0]))
    ref={}
    for i in range(1461):
        a,b=int(rise[i])+1,int(rise[i+1])+1
        if a%15==11 or (a%15==10 and b%15==12): ref[str(d0+D.timedelta(i))]=a
    df=sorted(set(got)^set(ref)); sk=[k for k in got if int(got[k])%15==10]
    print(n,len(ref),'ekadashi days; previously missing',len(sk),'e.g.',sk[:4],'; differ from reference',[(k,[round(rise[(D.date.fromisoformat(k)-d0).days+q],4) for q in (0,1)]) for k in df])
