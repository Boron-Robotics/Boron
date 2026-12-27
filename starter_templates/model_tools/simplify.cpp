// Simplifies triangle soups. stdin: int32 meshes; per mesh int32 tris, float maxErr, 9 float per tri. stdout: int32 tris + floats per mesh.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <queue>
#include <set>
#include <thread>
#include <vector>
using V=std::array<double,3>; V operator-(V a,V b){return{a[0]-b[0],a[1]-b[1],a[2]-b[2]};} double dot(V a,V b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
V cross(V a,V b){return{a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};} double len(V a){return std::sqrt(dot(a,a));}
struct Q{double a[10]={};double w=0; void plane(V n,double d,double k){double v[4]={n[0],n[1],n[2],d};int c=0;for(int i=0;i<4;i++)for(int j=i;j<4;j++)a[c++]+=k*v[i]*v[j];w+=k;}
 void add(const Q&o){for(int i=0;i<10;i++)a[i]+=o.a[i];w+=o.w;}
 double err(V p)const{double x=p[0],y=p[1],z=p[2];return a[0]*x*x+2*a[1]*x*y+2*a[2]*x*z+2*a[3]*x+a[4]*y*y+2*a[5]*y*z+2*a[6]*y+a[7]*z*z+2*a[8]*z+a[9];}
 bool best(V&p)const{double A=a[0],B=a[1],C=a[2],D=a[4],E=a[5],F=a[7];double c0=D*F-E*E,c1=C*E-B*F,c2=B*E-C*D,det=A*c0+B*c1+C*c2;double t=A+D+F;if(std::abs(det)<1e-4*t*t*t)return false;
  double r[3]={-a[3],-a[6],-a[8]};p={(c0*r[0]+c1*r[1]+c2*r[2])/det,(c1*r[0]+(A*F-C*C)*r[1]+(B*C-A*E)*r[2])/det,(c2*r[0]+(B*C-A*E)*r[1]+(A*D-B*B)*r[2])/det};return true;}};
struct M{std::vector<std::array<V,3>>t;double e;};
void run(M&m){
 std::vector<V>P;std::vector<std::array<int,3>>T;std::map<std::array<int64_t,3>,int>id;
 for(auto&t:m.t){std::array<int,3>k;for(int i=0;i<3;i++){std::array<int64_t,3>q;for(int c=0;c<3;c++)q[c]=std::llround(t[i][c]*1e7);auto[it,n]=id.emplace(q,(int)P.size());if(n)P.push_back(t[i]);k[i]=it->second;}if(k[0]!=k[1]&&k[1]!=k[2]&&k[0]!=k[2])T.push_back(k);}
 std::vector<Q>q(P.size());std::vector<std::vector<int>>F(P.size());std::vector<char>dead(T.size()),gone(P.size());std::vector<int>ver(P.size());std::map<std::pair<int,int>,std::vector<int>>E;
 for(int i=0;i<(int)T.size();i++){auto&t=T[i];V n=cross(P[t[1]]-P[t[0]],P[t[2]]-P[t[0]]);double l=len(n);if(l>0){for(double&c:n)c/=l;for(int v:t)q[v].plane(n,-dot(n,P[t[0]]),l/2);}
  for(int k=0;k<3;k++){F[t[k]].push_back(i);E[std::minmax(t[k],t[(k+1)%3])].push_back(i);}}
 for(auto&[e,f]:E)if(f.size()==1){auto&t=T[f[0]];V n=cross(P[t[1]]-P[t[0]],P[t[2]]-P[t[0]]),d=P[e.second]-P[e.first];V s=cross(n,d);double l=len(s);if(l>0){for(double&c:s)c/=l;double w=dot(d,d)*3;q[e.first].plane(s,-dot(s,P[e.first]),w);q[e.second].plane(s,-dot(s,P[e.first]),w);}}
 struct H{double c;int a,b,va,vb;V p;bool operator<(const H&o)const{return c>o.c;}};std::priority_queue<H>h;
 auto push=[&](int a,int b){Q s=q[a];s.add(q[b]);if(s.w<=0)return;V mid;for(int i=0;i<3;i++)mid[i]=(P[a][i]+P[b][i])/2;V p=mid;double L=len(P[a]-P[b]);
  if(!s.best(p)||len(p-mid)>L){p=mid;for(V c:{P[a],P[b]})if(s.err(c)<s.err(p))p=c;}double c=std::max(0.0,s.err(p))/s.w;h.push({c+1e-6*L*L,a,b,ver[a],ver[b],p});};
 for(auto&[e,f]:E)push(e.first,e.second);
 double lim=m.e*m.e;
 while(!h.empty()){H x=h.top();h.pop();if(x.c>lim)break;if(gone[x.a]||gone[x.b]||ver[x.a]!=x.va||ver[x.b]!=x.vb)continue;
  bool bad=false;for(int s=0;s<2&&!bad;s++){int v=s?x.b:x.a,o=s?x.a:x.b;for(int f:F[v]){if(dead[f])continue;auto t=T[f];if(t[0]==o||t[1]==o||t[2]==o)continue;V a[3],b[3];for(int i=0;i<3;i++){a[i]=P[t[i]];b[i]=t[i]==v?x.p:P[t[i]];}
    V n=cross(a[1]-a[0],a[2]-a[0]),k=cross(b[1]-b[0],b[2]-b[0]);double la=len(n),lb=len(k);if(lb<1e-14||(la>1e-14&&dot(n,k)<0.3*la*lb)){bad=true;break;}}}
  if(bad)continue;P[x.a]=x.p;q[x.a].add(q[x.b]);gone[x.b]=1;for(int f:F[x.b]){if(dead[f])continue;auto&t=T[f];bool has=false;for(int v:t)has|=v==x.a;if(has)dead[f]=1;else{for(int&v:t)if(v==x.b)v=x.a;F[x.a].push_back(f);}}
  auto&fa=F[x.a];fa.erase(std::remove_if(fa.begin(),fa.end(),[&](int f){return dead[f];}),fa.end());ver[x.a]++;std::set<int>nb;for(int f:fa)for(int v:T[f])if(v!=x.a)nb.insert(v);for(int v:nb)push(x.a,v);}
 m.t.clear();for(size_t i=0;i<T.size();i++)if(!dead[i])m.t.push_back({P[T[i][0]],P[T[i][1]],P[T[i][2]]});}
int main(){int32_t n;if(fread(&n,4,1,stdin)!=1)return 1;std::vector<M>m(n);for(auto&x:m){int32_t k;float e;if(fread(&k,4,1,stdin)!=1||fread(&e,4,1,stdin)!=1)return 1;x.e=e;std::vector<float>f(k*9);if(fread(f.data(),4,f.size(),stdin)!=f.size())return 1;for(int i=0;i<k;i++){std::array<V,3>t;for(int j=0;j<9;j++)t[j/3][j%3]=f[i*9+j];x.t.push_back(t);}}
 std::vector<std::thread>w;for(int j=0;j<6;j++)w.emplace_back([&,j]{for(size_t i=j;i<m.size();i+=6)run(m[i]);});for(auto&t:w)t.join();
 for(auto&x:m){int32_t k=x.t.size();fwrite(&k,4,1,stdout);for(auto&t:x.t)for(auto&v:t)for(double c:v){float f=c;fwrite(&f,4,1,stdout);}}}
