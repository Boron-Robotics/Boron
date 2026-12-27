# Makes walking_duck/duck.glb from the official files of Microduck (github.com/pollen-robotics, Apache-2.0):
#   c++ -O2 -std=c++20 simplify.cpp -o simplify
#   python3 make_duck.py <folder with robot_walk.xml and its .stl files> duck.glb      (needs numpy)
# It leaves out what cannot be seen, keeps the surface within 0.1 mm, doubles the size and lets the legs stand. The
# parts have the order and the places of those in walking_duck.cpp; tests/test_starters.cpp checks that.
import sys
sys.path.insert(0, __file__.rsplit('/', 1)[0])
from glb import *
import xml.etree.ElementTree as ET
src=sys.argv[1]; root=ET.parse(src+'/robot_walk.xml').getroot(); F=lambda s:np.array([float(x) for x in s.split()])
rgba={m.get('name'):tuple(F(m.get('rgba'))) for m in root.iter('material')}; mesh={}
for a in root.iter('asset'):
    for m in a.findall('mesh'): f=m.get('file').split('/')[-1]; mesh[m.get('name') or f[:-4]]=(f,F(m.get('scale','1 1 1')))
G=[];B=[]
def qn(e): q=F(e.get('quat','1 0 0 0')); return q/np.linalg.norm(q)
def body(b,R,t,par):
    W=R@mat(qn(b)); T=R@F(b.get('pos','0 0 0'))+t; j=b.find('joint'); i=len(B)
    B.append(dict(name=b.get('name'),parent=par,pos=T+W@F(j.get('pos','0 0 0')) if j is not None else T,axis=W@F(j.get('axis')) if j is not None else None,joint=j.get('name') if j is not None else None,range=np.degrees(F(j.get('range'))) if j is not None else None,mass=float(b.find('inertial').get('mass'))))
    for g in b.findall('geom'):
        if g.get('class')=='visual' and g.get('mesh'):
            f,s=mesh[g.get('mesh')]; v=((stl(src+'/'+f)*s)@mat(qn(g)).T+F(g.get('pos','0 0 0')))@W.T+T; G.append(dict(part=i,mesh=g.get('mesh'),v=v,c=rgba.get(g.get('material'),(.7,.7,.7,1))[:3]))
    for c in b.findall('body'): body(c,W,T,i)
for b in root.find('worldbody').findall('body'): body(b,np.eye(3),np.zeros(3),-1)
print(len(G),'pieces',sum(len(g['v']) for g in G))
# which pieces can be seen from outside
P=[];I=[];rng=np.random.default_rng(1)
for k,g in enumerate(G):
    t=g['v']; ar=np.linalg.norm(np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0]),axis=1)/2; n=max(400,int(ar.sum()*4e6)); f=rng.choice(len(t),n,p=ar/ar.sum()); u=rng.random((n,2)); s=u.sum(1)>1; u[s]=1-u[s]
    P.append(t[f,0]+u[:,:1]*(t[f,1]-t[f,0])+u[:,1:]*(t[f,2]-t[f,0])); I.append(np.full(n,k))
P=np.concatenate(P);I=np.concatenate(I); c=P.mean(0); seen=np.zeros(len(G))
for k in range(60):
    z=1-2*(k+.5)/60; a=k*2.39996; f=np.array([np.sqrt(1-z*z)*np.cos(a),np.sqrt(1-z*z)*np.sin(a),z]); r=np.cross(f,[0,0,1.]); r/=np.linalg.norm(r); u=np.cross(r,f); S=1/.0007
    x=((P-c)@r*S).astype(int)+400; y=((P-c)@u*S).astype(int)+400; d=P@f; o=np.argsort(d); im=np.full(800*800,-1); im[(y*800+x)[o]]=I[o]; h=np.bincount(im[im>=0],minlength=len(G)); seen=np.maximum(seen,h)
for g,s in zip(G,seen): g['seen']=s
keep=[g for g in G if g['seen']>=25]; print('hidden pieces dropped',len(G)-len(keep),'triangles left',sum(len(g['v']) for g in keep))
K=keep; T=simplify([g['v'] for g in keep],[.0001]*len(keep))
SC=2.
NAMES=['Body','Hip_Turn_L','Hip_Side_L','Thigh_L','Shin_L','Foot_L','Neck_Base','Neck','Head_Turn','Head','Beak','Hip_Turn_R','Hip_Side_R','Thigh_R','Shin_R','Foot_R']
# how far each part leans around the axis across the robot when it stands (degrees)
LEAN={'Thigh_L':-26,'Shin_L':-26,'Thigh_R':-26,'Shin_R':-26,'Neck_Base':-20}
o=B[0]['pos']; parts=[]; pos=[]; rot=[]
for i,b in enumerate(B):
    R=euler((0,LEAN.get(NAMES[i],0),0)); k=b['parent']; z=(b['pos']-o)*SC
    q=z if k<0 else pos[k]+rot[k]@(z-(B[k]['pos']-o)*SC); pos.append(q); rot.append(R)
    by={}
    for g,t in zip(K,T):
        if g['part']==i and len(t): by.setdefault(g['c'],[]).append(((t-o)*SC-z)@R.T+q)
    parts.append(dict(name=NAMES[i],parent=k,pos=q.round(4),rot=R,prims=[(c,*normals(np.concatenate(v))) for c,v in by.items()]))
    p=parts[-1]; a=(np.concatenate([x[1].reshape(-1,3) for x in p['prims']])-p['pos'])@R; lo,hi=a.min(0),a.max(0); print(f"{p['name']:12} at {p['pos']} lean {LEAN.get(NAMES[i],0)} centre {((lo+hi)/2).round(3)} half {((hi-lo)/2).round(3)} mass {b['mass']*8:.3f}")
print('lowest',min(x[1][...,2].min() for p in parts for x in p['prims']),'highest',max(x[1][...,2].max() for p in parts for x in p['prims']))
write(sys.argv[2],parts,'Made from Microduck by Pollen Robotics, Apache-2.0, changed')
