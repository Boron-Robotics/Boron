# Makes robot_arm/arm.glb from two models of the MuJoCo Menagerie (github.com/google-deepmind/mujoco_menagerie),
# kuka_iiwa_14 (BSD-3) and robotiq_2f85 (BSD-2):
#   c++ -O2 -std=c++20 simplify.cpp -o simplify
#   python3 make_arm.py <folder with both> arm.glb      (needs numpy)
# Plain rings replace the two with the maker's name. The parts have the order and the places of those in
# robot_arm.cpp; tests/test_starters.cpp checks that.
import sys
sys.path.insert(0, __file__.rsplit('/', 1)[0])
from glb import *
A=np.array; F=lambda s:A([float(x) for x in s.split()]); IW=sys.argv[1]+'/kuka_iiwa_14/assets/'; RQ=sys.argv[1]+'/robotiq_2f85/assets/'
J2,J4=7,80; dr=lambda d:A([np.sin(np.radians(d)),0,np.cos(np.radians(d))])
def objt(f):
    V=[];T=[]
    for l in open(f):
        s=l.split()
        if s and s[0]=='v': V.append([float(x) for x in s[1:4]])
        elif s and s[0]=='f': c=[int(x.split('/')[0])-1 for x in s[1:]]; T+=[[c[0],c[i],c[i+1]] for i in range(1,len(c)-1)]
    return A(V)[A(T)]
def ring(N=96,r=.068,h=.033):
    a=np.linspace(0,2*np.pi,N+1); lo=np.stack([r*np.cos(a),r*np.sin(a),0*a],1); hi=lo+[0,0,h]; return A([q for i in range(N) for q in([lo[i],lo[i+1],hi[i+1]],[lo[i],hi[i+1],hi[i]])])
SILVER,ORANGE,RING,DARK,MID=(.75,.76,.78),(1.,.4235,.0392),(.88,.88,.88),(.15,.15,.15),(.46,.46,.46)
q=lambda *v:mat(A(v,float)/np.linalg.norm(v)); rz=lambda d:euler((0,0,d))
# the arm, joint by joint, in the pose it starts with
chain=[('Base',(0,0,0),q(1,0,0,0),0,[('link_0',SILVER)]),('Shoulder',(0,0,.1575),q(1,0,0,0),0,[('link_1',SILVER)]),('Upper_Arm',(0,0,.2025),q(0,0,1,1),J2,[('link_2_orange',ORANGE),('link_2_grey',SILVER)]),
 ('Upper_Turn',(0,.2045,0),q(0,0,1,1),0,[('link_3',SILVER),('ring',RING)]),('Forearm',(0,0,.2155),q(1,1,0,0),-J4,[('link_4_orange',ORANGE),('link_4_grey',SILVER)]),('Forearm_Turn',(0,.1845,0),q(0,0,1,1),0,[('link_5',SILVER),('ring',RING)]),
 ('Wrist',(0,0,.2155),q(1,1,0,0),180-J2-J4,[('link_6_orange',ORANGE),('link_6_grey',SILVER)]),('Flange',(0,.081,0),q(0,0,1,1),90,[('link_7',SILVER)])]
frames=dict(Upper_Arm=(0,J2,0),Upper_Turn=(0,J2,0),Forearm=(0,J2+J4,0),Forearm_Turn=(0,J2+J4,0))
R,T=np.eye(3),np.zeros(3); parts=[];raw=[]
def part(name,parent,pos,rot=(0,0,0)): parts.append(dict(name=name,parent=parent,pos=A(pos,float).round(5),euler=rot,rot=euler(rot))); raw.append([]); return len(parts)-1
for i,(n,t,r,a,ms) in enumerate(chain):
    T=R@A(t)+T; R=R@r@rz(a); k=part(n,i-1,T,frames.get(n,(0,0,0)))
    for m,c in ms: v=ring() if m=='ring' else objt(IW+m+'.obj'); raw[k].append((c,v@R.T+T))
print('hand points',(R@[0,0,1]).round(3),'fingers along',(R@q(1,0,0,-1)@[0,1,0]).round(3))
g=lambda f,Rm,t:(stl(RQ+f+'.stl',.001)@Rm.T+t)@R.T+T
m0=A([0,0,.045+.007]); R1=q(1,0,0,-1); b0=m0+[0,0,.0038]; W=lambda p:R@p+T
palm=part('Gripper',7,W(m0)); raw[palm]+=[(DARK,g('base_mount',np.eye(3),m0)),(DARK,g('base',R1,b0))]
HALF=15  # degrees that the hand is closed as built, so that the grip can go both ways from there
for side,sg in(('L',1),('R',-1)):
    f=R1 if sg*(R@R1@[0,1,0])[1]>0 else R1@q(0,0,0,1); at=lambda *p:b0+f@A(p); H=euler((-HALF*sg,0,0))
    turned=lambda v,pivot:(v-pivot)@H.T+pivot
    a=W(at(0,.0306011,.054904)); o=part('Outer_Link_'+side,palm,a,(-HALF*sg,0,0)); raw[o]+=[(MID,turned(g('driver',f,at(0,.0306011,.054904)),a)),(DARK,turned(g('coupler',f,at(0,.0621011,.050804)),a))]
    a=W(at(0,.0132,.0609)); n=part('Inner_Link_'+side,palm,a,((40-HALF)*sg,0,0)); raw[n]+=[(DARK,turned(g('spring_link',f,at(0,.0132,.0609)),a))]
    b=W(at(0,.0502,.1049)); c=turned(b,a); e=part('Finger_'+side,n,c); fo=(0,.0682,.0984)  # stays upright
    raw[e]+=[(col,g(m,f,at(*x))+c-b) for m,x,col in(('follower',fo,DARK),('pad',(0,.0493,.11192),MID),('silicone_pad',(0,.0493,.11192),DARK))]
flat=[(i,c,v) for i,l in enumerate(raw) for c,v in l]; out=simplify([v for _,_,v in flat],[.00015]*len(flat)); print('before',sum(len(v) for *_,v in flat),'after',sum(map(len,out)))
for i,p in enumerate(parts):
    by={}
    for (k,c,_),t in zip(flat,out):
        if k==i and len(t): by.setdefault(c,[]).append(t)
    p['prims']=[(c,*normals(np.concatenate(v))) for c,v in by.items()]; a=(np.concatenate([x[1].reshape(-1,3) for x in p['prims']])-p['pos'])@p['rot']; lo,hi=a.min(0),a.max(0)
    print(f"{p['name']:14} at {p['pos'].round(4)} turned {p['euler']} centre {((lo+hi)/2).round(4)} half {((hi-lo)/2).round(4)}")
write(sys.argv[2],parts,'Made from the KUKA LBR iiwa 14 of Drake and the Robotiq 2F-85 of ROS-Industrial, BSD licenses, changed')
