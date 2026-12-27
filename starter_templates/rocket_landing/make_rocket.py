# Makes rocket.glb, our own design: python3 make_rocket.py rocket.glb   (needs numpy)
# x ahead, y left, z up, in metres from the middle of the body. The parts have the order and the places of those in
# rocket_landing.cpp; tests/test_starters.cpp checks that.
import sys,json,struct,numpy as np
C=[1,2,0]  # to glTF: x left, y up, z ahead
SRGB=dict(white=(.93,.94,.95),dark=(.16,.18,.21),grey=(.45,.48,.52),blue=(.20,.50,.93),metal=(.66,.68,.71),soot=(.07,.07,.08))
LOOK=dict(metal=(.5,.4),grey=(.2,.5))
A=np.array; unit=lambda v:v/np.linalg.norm(v)
class Part:
    def __init__(s,name,pivot,parent=None,rot=np.eye(3)): s.name,s.pivot,s.parent,s.rot,s.g=name,A(pivot,float),parent,rot,{}
    def tri(s,m,v,n): s.g.setdefault(m,[]).append((A(v,float).reshape(-1,3,3),A(n,float).reshape(-1,3,3)))
    def quad(s,m,q,n): s.tri(m,[q[0],q[1],q[2],q[0],q[2],q[3]],[n[0],n[1],n[2],n[0],n[2],n[3]])
    def lathe(s,m,prof,at=(0,0,0),axis=(0,0,1),seg=48,crease=30,inside=False):
        """prof: (radius, height) from the bottom up"""
        p=A(prof,float); d=np.diff(p,axis=0); L=np.hypot(*d.T); d=d[L>1e-9]; p=np.concatenate([p[:1],p[1:][L>1e-9]])
        fn=np.stack([d[:,1],-d[:,0]],1); fn/=np.linalg.norm(fn,axis=1)[:,None]; fn*=-1 if inside else 1
        ax=unit(A(axis,float)); e1=unit(np.cross(ax,[0,0,1] if abs(ax[2])<.9 else [1,0,0])); e2=np.cross(ax,e1); at=A(at,float); a=np.linspace(0,2*np.pi,seg+1)
        dirs=[np.cos(t)*e1+np.sin(t)*e2 for t in a]; P=lambda q,i:at+q[0]*dirs[i]+q[1]*ax; N=lambda q,i:unit(q[0]*dirs[i]+q[1]*ax)
        for k in range(len(d)):
            lo=hi=fn[k]
            if k and fn[k]@fn[k-1]>np.cos(np.radians(crease)): lo=unit(fn[k]+fn[k-1])
            if k<len(d)-1 and fn[k]@fn[k+1]>np.cos(np.radians(crease)): hi=unit(fn[k]+fn[k+1])
            for i in range(seg): s.quad(m,[P(p[k],i),P(p[k],i+1),P(p[k+1],i+1),P(p[k+1],i)],[N(lo,i),N(lo,i+1),N(hi,i+1),N(hi,i)])
    def rod(s,m,a,b,r0,r1=None,seg=20):
        a,b=A(a,float),A(b,float); r1=r1 or r0; L=np.linalg.norm(b-a); s.lathe(m,[(0,0),(r0,0),(r1,L),(0,L)],a,b-a,seg)
    def beam(s,m,a,b,side,w0,h0,w1,h1):
        """a tapered box from a to b; w is along `side`"""
        a,b=A(a,float),A(b,float); ax=unit(b-a); u=unit(A(side,float)-ax*(A(side,float)@ax)); v=np.cross(ax,u)
        q=[[c+x*w/2*u+y*h/2*v for x,y in((-1,-1),(1,-1),(1,1),(-1,1))] for c,w,h in((a,w0,h0),(b,w1,h1))]
        for f in ([q[0][i] for i in range(4)],q[1],*[[q[0][i],q[0][(i+1)%4],q[1][(i+1)%4],q[1][i]] for i in range(4)]):
            n=np.cross(f[1]-f[0],f[2]-f[0]); n=unit(n); n=n if n@(np.mean(f,0)-(a+b)/2)>0 else -n; s.quad(m,f,[n]*4)
def lean(d,deg):  # around the axis across `d`
    k=np.cross(d,[0,0,1]); a=np.radians(deg); K=A([[0,-k[2],k[1]],[k[2],0,-k[0]],[-k[1],k[0],0]]); return np.eye(3)+np.sin(a)*K+(1-np.cos(a))*K@K
parts=[]
def part(*a): parts.append(Part(*a)); return parts[-1]
body=part('Body',(0,0,0))
R=.35
body.lathe('dark',[(0,-1.5),(.30,-1.5),(.36,-1.46),(.36,-1.12),(R,-1.08)])                       # engine bay
body.lathe('white',[(R,-1.08),(R,.78)])
body.lathe('blue',[(R,.78),(R,.86)]); body.lathe('dark',[(R,.86),(R,1.36)]); body.lathe('white',[(R,1.36),(R,1.5),(0,1.5)])
for z in(-.62,-.1,.42): body.lathe('grey',[(R,z-.012),(R+.006,z-.008),(R+.006,z+.008),(R,z+.012)])  # seams
for t in(45,225):                                                                                  # cable ducts
    d=A([np.cos(np.radians(t)),np.sin(np.radians(t)),0]); side=A([-d[1],d[0],0]); body.beam('grey',d*(R+.008)+[0,0,-1.06],d*(R+.008)+[0,0,.76],side,.07,.04,.07,.04)
body.lathe('metal',[(.10,-1.56),(.16,-1.5)])                                                       # engine mount
nose=part('Nose',(0,0,1.5),body)
z=np.linspace(0,1,15); nose.lathe('white',[(R*np.sqrt(1-t**2.2),1.5+.48*t) for t in z[:11]])
nose.lathe('blue',[(R*np.sqrt(max(0,1-t**2.2)),1.5+.48*t) for t in np.linspace(z[10],1,8)])
ring=part('Engine_Ring',(0,0,-1.55),body)
a=np.linspace(-np.pi/2,np.pi/2,13); ring.lathe('metal',[(.10*np.cos(t),-1.55+.10*np.sin(t)) for t in a],seg=32)
noz=part('Nozzle',(0,0,-1.72),ring)
bell=[(.085+.135*t**.62,-1.63-.21*t) for t in np.linspace(0,1,12)]
noz.lathe('metal',bell[::-1]+[(.085,-1.60),(.05,-1.58)],crease=40)
noz.lathe('soot',[(r-.012,h) for r,h in bell[::-1]]+[(0,-1.63)],inside=True,crease=40)
noz.lathe('metal',[(.208,-1.84),(.226,-1.84),(.226,-1.822),(.205,-1.822)])
for t in np.linspace(.25,.8,3): r,h=.085+.135*t**.62,-1.63-.21*t; noz.lathe('grey',[(r,h-.008),(r+.008,h-.004),(r+.008,h+.004),(r-.002,h+.008)])
for n,d in(('Front',(1,0,0)),('Left',(0,1,0)),('Back',(-1,0,0)),('Right',(0,-1,0))):
    d=A(d,float); s=np.cross([0,0,1],d); at=lambda o,h,w=0:d*o+s*w+A([0,0,h])
    body.beam('metal',at(R+.005,-1.20),at(R+.005,-1.06),s,.17,.05,.17,.05)                        # leg hinge
    body.lathe('metal',[(.0,0),(.045,0),(.045,.02),(.03,.02),(.022,.005),(0,.005)],at(R-.004,1.25),d,20)  # side thruster
    leg=part('Leg_'+n,at(.7,-1.55),body,lean(d,40))
    leg.rod('metal',at(.375,-1.13,-.10),at(.375,-1.13,.10),.026)
    leg.beam('white',at(.385,-1.12),at(1.03,-1.95),s,.17,.05,.085,.045)
    leg.beam('blue',at(.835,-1.665),at(.885,-1.729),s,.121,.056,.116,.055)
    for w in(-.05,.05): leg.rod('metal',at(.36,-1.40,w),at(.80,-1.655,w*.6),.017)                 # braces
    leg.rod('grey',at(.36,-1.40,-.075),at(.36,-1.40,.075),.024)
    foot=part('Foot_'+n,at(1.07,-2.03),leg)
    a2=np.linspace(0,np.pi/2,6); foot.lathe('metal',[(.045*np.cos(t),-1.995+.05*np.sin(t)) for t in a2],d*1.05)
    foot.lathe('dark',[(0,-2.06),(.165,-2.06),(.18,-2.045),(.18,-2.025),(.15,-2.005),(0,-1.995)],d*1.07,seg=32)
    fin=part('Fin_'+n,at(.58,1.05),body)
    fin.rod('metal',at(R-.02,1.05),at(.42,1.05),.035)
    i0,i1,w,h=.41,.75,.17,.05; k=5
    for a_,b_ in((at(i0,1.05,-w),at(i0,1.05,w)),(at(i1,1.05,-w),at(i1,1.05,w))): fin.beam('grey',a_,b_,d,.018,2*h,.018,2*h)
    for q in(-w,w): fin.beam('grey',at(i0-.009,1.05,q),at(i1+.009,1.05,q),s,.018,2*h,.018,2*h)
    for j in range(1,k):
        o=i0+(i1-i0)*j/k; fin.beam('grey',at(o,1.05,-w),at(o,1.05,w),d,.009,2*h-.012,.009,2*h-.012)
        q=-w+2*w*j/k; fin.beam('grey',at(i0,1.05,q),at(i1,1.05,q),s,.009,2*h-.012,.009,2*h-.012)
buf=bytearray();views=[];acc=[];meshes=[];nodes=[];mats=[];tot=0;pts=[]
def add(x,c,ty,tg):
    views.append(dict(buffer=0,byteOffset=len(buf),byteLength=x.nbytes,target=tg)); buf.extend(x.tobytes())
    o=dict(bufferView=len(views)-1,componentType=c,count=len(x),type=ty)
    if ty=='VEC3': o.update(min=x.min(0).tolist(),max=x.max(0).tolist())
    acc.append(o); return len(acc)-1
lin=lambda x:x/12.92 if x<=.04045 else ((x+.055)/1.055)**2.4
mi={}
for k,c in SRGB.items(): mi[k]=len(mats); me,ro=LOOK.get(k,(0,.5)); mats.append(dict(name=k,pbrMetallicRoughness=dict(baseColorFactor=[lin(x) for x in c]+[1],metallicFactor=me,roughnessFactor=ro)))
for i,p in enumerate(parts):
    pr=[]; al=[]
    for m,l in p.g.items():
        v=np.concatenate([x[0] for x in l]); n=np.concatenate([x[1] for x in l]); f=np.cross(v[:,1]-v[:,0],v[:,2]-v[:,0]); ok=np.linalg.norm(f,axis=1)>1e-12; v,n,f=v[ok],n[ok],f[ok]
        bad=(f*n.sum(1)).sum(1)<0; v[bad]=v[bad][:,::-1]; n[bad]=n[bad][:,::-1]; tot+=len(v); al.append(v.reshape(-1,3))
        u,ix=np.unique(np.concatenate([((v-p.pivot)@p.rot).reshape(-1,3)[:,C],(n@p.rot).reshape(-1,3)[:,C]],1).astype('<f4').round(5),axis=0,return_inverse=True)
        nn=u[:,3:]/np.linalg.norm(u[:,3:],axis=1)[:,None]
        pr.append(dict(attributes=dict(POSITION=add(u[:,:3].astype('<f4'),5126,'VEC3',34962),NORMAL=add(nn.astype('<f4'),5126,'VEC3',34962)),indices=add(ix.reshape(-1).astype('<u4'),5125,'SCALAR',34963),material=mi[m]))
    al=np.concatenate(al); pts.append(al); meshes.append(dict(name=p.name,primitives=pr)); q=p.parent.rot if p.parent else np.eye(3); o=q.T@(p.pivot-(p.parent.pivot if p.parent else 0)); w=q.T@p.rot
    c=np.sqrt(max(0,1+np.trace(w)))/2; turn=A([w[2,1]-w[1,2],w[0,2]-w[2,0],w[1,0]-w[0,1]])/(4*c)
    nodes.append(dict(name=p.name,mesh=i,translation=o[C].tolist(),rotation=[*turn[C].tolist(),float(c)]))
    if p.parent: nodes[parts.index(p.parent)].setdefault('children',[]).append(i)
P=np.concatenate(pts); print('parts',len(parts),'triangles',tot,'size',np.ptp(P,axis=0).round(2))
g=dict(asset=dict(version='2.0',generator='Boron landing rocket, original design'),scene=0,scenes=[dict(nodes=[0])],nodes=nodes,meshes=meshes,materials=mats,accessors=acc,bufferViews=views,buffers=[dict(byteLength=len(buf))])
j=json.dumps(g).encode(); j+=b' '*(-len(j)%4)
open(sys.argv[1],'wb').write(struct.pack('<III',0x46546C67,2,28+len(j)+len(buf))+struct.pack('<II',len(j),0x4E4F534A)+j+struct.pack('<II',len(buf),0x4E4942)+buf)
