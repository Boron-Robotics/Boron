"""Helps make_duck.py and make_arm.py: turns, STL files, fewer triangles, and writing a .glb."""
import json,struct,subprocess,numpy as np
C=[1,2,0]  # ours (x ahead, y left, z up) to glTF (x left, y up, z ahead)
def mat(q): w,x,y,z=q; return np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])
def quat_of(R):
    K=np.array([[R[0,0]-R[1,1]-R[2,2],0,0,0],[R[0,1]+R[1,0],R[1,1]-R[0,0]-R[2,2],0,0],[R[0,2]+R[2,0],R[1,2]+R[2,1],R[2,2]-R[0,0]-R[1,1],0],[R[2,1]-R[1,2],R[0,2]-R[2,0],R[1,0]-R[0,1],R.trace()]])/3
    w,v=np.linalg.eigh(K,'L'); x,y,z,w=v[:,-1]; q=np.array([w,x,y,z]); return q if w>=0 else -q
def euler(r):  # as MatFromEulerDeg: Rz*Ry*Rx
    x,y,z=np.radians(r); cx,sx,cy,sy,cz,sz=np.cos(x),np.sin(x),np.cos(y),np.sin(y),np.cos(z),np.sin(z)
    return np.array([[cz,-sz,0],[sz,cz,0],[0,0,1]])@np.array([[cy,0,sy],[0,1,0],[-sy,0,cy]])@np.array([[1,0,0],[0,cx,-sx],[0,sx,cx]])
def stl(f,s=1.):
    b=open(f,'rb').read(); c=struct.unpack('<I',b[80:84])[0]; assert len(b)==84+50*c,f
    return np.frombuffer(b,np.dtype([('n','<f4',3),('v','<f4',(3,3)),('a','<u2')]),offset=84)['v'].astype(float)*s
def simplify(ms,err):
    b=struct.pack('<i',len(ms))+b''.join(struct.pack('<if',len(m),e)+m.astype('<f4').tobytes() for m,e in zip(ms,err)); o=subprocess.run([__file__.rsplit('/',1)[0]+'/simplify'],input=b,capture_output=True,check=True).stdout
    r=[];a=0
    for _ in ms: k=struct.unpack_from('<i',o,a)[0]; r.append(np.frombuffer(o,'<f4',k*9,a+4).reshape(-1,3,3).astype(float)); a+=4+36*k
    return r
def normals(t,crease=35):
    """smooth where the surface bends by less than `crease`"""
    f=np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0]); l=np.linalg.norm(f,axis=1); ok=l>1e-13; t,f,l=t[ok],f[ok],l[ok]; u=f/l[:,None]
    _,ix=np.unique(t.reshape(-1,3).round(6),axis=0,return_inverse=True); ix=ix.reshape(-1); o=np.argsort(ix,kind='stable'); n=np.empty((len(ix),3)); st=np.flatnonzero(np.r_[True,np.diff(ix[o])>0]); en=np.r_[st[1:],len(o)]; c=np.cos(np.radians(crease))
    for a,b in zip(st,en):
        k=o[a:b]; F=k//3; m=(u[F]@u[F].T>c)@(f[F]); n[k]=m/np.linalg.norm(m,axis=1)[:,None]
    return t,n.reshape(-1,3,3)
lin=lambda x:x/12.92 if x<=.04045 else ((x+.055)/1.055)**2.4
def write(path,parts,generator):
    """parts: dict(name,parent index or -1,pos,rot 3x3,prims=[(color srgb, tris, normals)]) in our axes, all in the robot frame"""
    buf=bytearray();views=[];acc=[];meshes=[];nodes=[];mats=[];mi={};tot=0
    def add(x,c,ty,tg):
        views.append(dict(buffer=0,byteOffset=len(buf),byteLength=x.nbytes,target=tg)); buf.extend(x.tobytes()); buf.extend(b'\0'*(-len(buf)%4)); o=dict(bufferView=len(views)-1,componentType=c,count=len(x),type=ty)
        if ty=='VEC3' and c==5126: o.update(min=x.min(0).tolist(),max=x.max(0).tolist())
        acc.append(o); return len(acc)-1
    for i,p in enumerate(parts):
        pr=[]
        for col,t,n in p['prims']:
            t=(t-p['pos'])@p['rot']; n=n@p['rot']; tot+=len(t); u,ix=np.unique(np.concatenate([t.reshape(-1,3)[:,C],n.reshape(-1,3)[:,C]],1).astype('<f4').round(5),axis=0,return_inverse=True); ix=ix.reshape(-1)
            if col not in mi: mi[col]=len(mats); mats.append(dict(name='color_%d'%len(mats),pbrMetallicRoughness=dict(baseColorFactor=[lin(x) for x in col[:3]]+[1],metallicFactor=0,roughnessFactor=.6)))
            nn=u[:,3:]/np.linalg.norm(u[:,3:],axis=1)[:,None]; big=len(u)>65535
            pr.append(dict(attributes=dict(POSITION=add(u[:,:3].astype('<f4'),5126,'VEC3',34962),NORMAL=add(nn.astype('<f4'),5126,'VEC3',34962)),indices=add(ix.astype('<u4' if big else '<u2'),5125 if big else 5123,'SCALAR',34963),material=mi[col]))
        meshes.append(dict(name=p['name'],primitives=pr)); q=parts[p['parent']] if p['parent']>=0 else dict(pos=np.zeros(3),rot=np.eye(3)); r=quat_of(q['rot'].T@p['rot']); t=q['rot'].T@(p['pos']-q['pos'])
        nodes.append(dict(name=p['name'],mesh=i,translation=t[C].tolist(),rotation=[*r[1:][C].tolist(),float(r[0])]))
        if p['parent']>=0: nodes[p['parent']].setdefault('children',[]).append(i)
    g=dict(asset=dict(version='2.0',generator=generator),scene=0,scenes=[dict(nodes=[i for i,p in enumerate(parts) if p['parent']<0])],nodes=nodes,meshes=meshes,materials=mats,accessors=acc,bufferViews=views,buffers=[dict(byteLength=len(buf))])
    j=json.dumps(g).encode(); j+=b' '*(-len(j)%4); open(path,'wb').write(struct.pack('<III',0x46546C67,2,28+len(j)+len(buf))+struct.pack('<II',len(j),0x4E4F534A)+j+struct.pack('<II',len(buf),0x4E4942)+buf); print(path,len(parts),'parts',tot,'triangles',round((28+len(j)+len(buf))/1e6,2),'MB')
