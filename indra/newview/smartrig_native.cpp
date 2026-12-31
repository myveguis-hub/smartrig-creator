// SPDX-License-Identifier: LGPL-2.1-only
#include "smartrig_native.h"
#include <expat.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <memory>
#include <numeric>
#include <queue>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace smartrig {
namespace {
using std::string; using std::vector;
void require(bool v,const char* msg){if(!v)throw std::runtime_error(msg);}
struct Node {string tag,text;std::map<string,string> attr;vector<Node> children;
 string a(const string&k) const {auto i=attr.find(k);return i==attr.end()?"":i->second;}
 Node* find(const string& k){for(auto&c:children)if(c.tag==k)return &c;return nullptr;}
 const Node* find(const string& k)const{for(auto&c:children)if(c.tag==k)return &c;return nullptr;}
 Node& need(const string&k){auto*p=find(k);require(p!=nullptr,("Missing "+k).c_str());return *p;}
 const Node& need(const string&k)const{auto*p=find(k);require(p!=nullptr,("Missing "+k).c_str());return *p;}
};
struct Parser {Node root; vector<Node*> stack;XML_Parser p{};bool error{};std::size_t n{};
 static void XMLCALL start(void* ptr,const XML_Char* name,const XML_Char**attrs){auto& s=*static_cast<Parser*>(ptr);try{
 if(s.stack.size()>100||++s.n>2000000){s.error=true;XML_StopParser(s.p,XML_FALSE);return;}
 Node temp;temp.tag=name;for(;*attrs;attrs+=2)temp.attr[attrs[0]]=attrs[1];
 if(s.stack.empty()){s.root=std::move(temp);s.stack.push_back(&s.root);}else{auto*top=s.stack.back();top->children.push_back(std::move(temp));s.stack.push_back(&top->children.back());}
 }catch(...){s.error=true;XML_StopParser(s.p,XML_FALSE);}}
 static void XMLCALL end(void* ptr,const XML_Char*){auto&s=*static_cast<Parser*>(ptr);if(!s.stack.empty())s.stack.pop_back();}
 static void XMLCALL data(void*ptr,const XML_Char*t,int len){auto&s=*static_cast<Parser*>(ptr);try{if(!s.stack.empty())s.stack.back()->text.append(t,len);}catch(...){s.error=true;XML_StopParser(s.p,XML_FALSE);}}
 static void XMLCALL doctype(void*ptr,const XML_Char*,const XML_Char*,const XML_Char*,int){auto&s=*static_cast<Parser*>(ptr);s.error=true;XML_StopParser(s.p,XML_FALSE);}
 Node parse(const string& path){std::ifstream f(std::filesystem::u8path(path),std::ios::binary);require(bool(f),"Cannot open DAE.");
 p=XML_ParserCreate(nullptr);require(p!=nullptr,"XML parser unavailable");std::unique_ptr<std::remove_pointer_t<XML_Parser>,decltype(&XML_ParserFree)> guard(p,XML_ParserFree);
 XML_SetUserData(p,this);XML_SetElementHandler(p,start,end);XML_SetCharacterDataHandler(p,data);XML_SetStartDoctypeDeclHandler(p,doctype);
 std::array<char,65536> buf;std::size_t total=0;while(true){f.read(buf.data(),buf.size());auto count=f.gcount(); total+=(std::size_t)count;require(total<128ull*1024*1024,"DAE too large.");
 bool done=f.eof();require(XML_Parse(p,buf.data(),(int)count,done)==XML_STATUS_OK&&!error,"Unsupported or invalid XML.");if(done)break;require(bool(f),"File read error.");}
 require(root.tag=="COLLADA","Expected COLLADA DAE.");return std::move(root);}
};
string escape(const string&s){string r;for(char c:s){switch(c){case '&':r+="&amp;";break;case '<':r+="&lt;";break;case '>':r+="&gt;";break;case '"':r+="&quot;";break;default:r+=c;}}return r;}
void write(std::ostream&o,const Node&n){o<<'<'<<n.tag;for(const auto&a:n.attr)o<<' '<<a.first<<"=\""<<escape(a.second)<<"\"";o<<'>';o<<escape(n.text);for(const auto&c:n.children)write(o,c);o<<"</"<<n.tag<<">\n";}
template<class T> vector<T> nums(const string&s){std::istringstream f(s);f.imbue(std::locale::classic());vector<T> v;T x;while(f>>x)v.push_back(x);require(f.eof(),"Invalid numeric list.");return v;}
template<> vector<string> nums<string>(const string&s){std::istringstream f(s);vector<string> v;string x;while(f>>x)v.push_back(x);return v;}
template<class T> string list(const vector<T>&v){std::ostringstream o;o.imbue(std::locale::classic());o<<std::setprecision(10);for(const auto&x:v)o<<x<<' ';return o.str();}
const Node& byid(const Node&parent,const string& id){require(!id.empty()&&id[0]=='#',"Invalid local XML reference.");for(auto& c:parent.children)if(c.a("id")==id.substr(1))return c;throw std::runtime_error("Missing referenced data.");}
const Node& input(const Node&n,const string&semantic){for(auto&c:n.children)if(c.tag=="input"&&c.a("semantic")==semantic)return c;throw std::runtime_error("Missing input "+semantic);}
int offset(const Node&n){return n.a("offset").empty()?0:std::stoi(n.a("offset"));}
int stride(const Node&n){int s=0;for(auto&c:n.children)if(c.tag=="input")s=std::max(s,offset(c)+1);require(s>0&&s<=16,"Unsupported input layout.");return s;}
void only_one(const Node& n,const string& tag){int count=0;for(const auto& c:n.children)if(c.tag==tag)++count;require(count==1,"Expected exactly one mesh/controller. Join or export separately.");}
struct V {double x{},y{},z{};double operator[](int a)const{return a==0?x:a==1?y:z;} V operator+(V b)const{return{x+b.x,y+b.y,z+b.z};}V operator-(V b)const{return{x-b.x,y-b.y,z-b.z};}V operator*(double k)const{return{x*k,y*k,z*k};}double dot(V b)const{return x*b.x+y*b.y+z*b.z;}double d2()const{return dot(*this);} V cross(V b)const{return{y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};} };
using Tri=std::array<int,3>;
using Row=std::map<int,double>;
struct Mesh {vector<V> p;vector<Tri> t;string id;};
void asset(const Node&r){auto&a=r.need("asset");require(a.need("up_axis").text.find("Z_UP")!=string::npos,"Use Z_UP DAE.");require(std::abs(std::stod(a.need("unit").a("meter"))-1.)<1e-8,"Use meter scale.");}
Mesh mesh(const Node&r){asset(r);auto&g=r.need("library_geometries");only_one(g,"geometry");auto&geo=g.need("geometry");auto&m=geo.need("mesh");Mesh out;out.id=geo.a("id");auto&vs=m.need("vertices");auto&pos=byid(m,input(vs,"POSITION").a("source"));
 auto f=nums<double>(pos.need("float_array").text);require(f.size()%3==0&&f.size()/3<500001,"Invalid positions or too many vertices.");auto&acc=pos.need("technique_common").need("accessor");require(acc.a("stride")=="3"&&(acc.a("offset").empty()||acc.a("offset")=="0")&&std::stoull(acc.a("count"))==f.size()/3,"Unsupported position accessor.");for(std::size_t i=0;i<f.size();i+=3){require(std::isfinite(f[i])&&std::isfinite(f[i+1])&&std::isfinite(f[i+2]),"Nonfinite position.");out.p.push_back({f[i],f[i+1],f[i+2]});}
 for(auto&c:m.children){if(c.tag=="polylist"||c.tag=="polygons"||c.tag=="trifans"||c.tag=="tristrips")throw std::runtime_error("Use triangulated DAE.");if(c.tag!="triangles")continue;int st=stride(c),off=offset(input(c,"VERTEX"));require(off>=0&&off<st,"Invalid triangle layout.");auto p=nums<int>(c.need("p").text);require(p.size()%(3*st)==0,"Invalid triangle array.");for(std::size_t i=0;i<p.size();i+=3*st){Tri t{p[i+off],p[i+st+off],p[i+2*st+off]};for(int j:t)require(j>=0&&(std::size_t)j<out.p.size(),"Triangle index out of bounds.");out.t.push_back(t);}}
 require(!out.t.empty()&&!out.p.empty(),"Empty mesh.");return out;}
void identity(const Node& n){auto v=nums<double>(n.text);require(v.size()==16,"Invalid transform.");for(int i=0;i<16;++i)require(std::abs(v[i]-(i%5==0?1.0:0.0))<1e-5,"Nonidentity model/bind shape transform. Use aligned neutral DAE.");}
struct Ref {Mesh m;vector<string> names;vector<double> binds;vector<Row> w;Node controller;};
Row norm(Row r){vector<std::pair<int,double>>v(r.begin(),r.end());std::sort(v.begin(),v.end(),[](auto a,auto b){return a.second==b.second?a.first<b.first:a.second>b.second;});if(v.size()>4)v.resize(4);double sum=0;for(auto p:v)if(p.second>1e-8)sum+=p.second;require(sum>0,"Unweighted vertex.");r.clear();for(auto p:v)if(p.second>1e-8)r[p.first]=p.second/sum;return r;}
Ref reference(const Node&r){Ref x;x.m=mesh(r);auto& cs=r.need("library_controllers");only_one(cs,"controller");x.controller=cs.need("controller");auto&s=x.controller.need("skin");require(s.a("source")=="#"+x.m.id,"Skin geometry mismatch.");identity(s.need("bind_shape_matrix"));auto&j=s.need("joints");auto&ns=byid(s,input(j,"JOINT").a("source"));auto*na=ns.find("Name_array");if(!na)na=ns.find("IDREF_array");require(na!=nullptr,"Missing joints.");x.names=nums<string>(na->text);require(!x.names.empty()&&x.names.size()<=110&&std::set<string>(x.names.begin(),x.names.end()).size()==x.names.size(),"Unsupported joint palette.");auto&bs=byid(s,input(j,"INV_BIND_MATRIX").a("source"));auto bm=nums<double>(bs.need("float_array").text);x.binds=bm;require(bm.size()==16*x.names.size()&&std::all_of(bm.begin(),bm.end(),[](double v){return std::isfinite(v);}),"Invalid inverse binds.");
 auto&vw=s.need("vertex_weights");require(input(vw,"JOINT").a("source")==input(j,"JOINT").a("source"),"Joint sources differ.");auto&ws=byid(s,input(vw,"WEIGHT").a("source"));auto w=nums<double>(ws.need("float_array").text);auto vc=nums<int>(vw.need("vcount").text),v=nums<int>(vw.need("v").text);int st=stride(vw),jo=offset(input(vw,"JOINT")),wo=offset(input(vw,"WEIGHT"));require(vc.size()==x.m.p.size(),"Weight count mismatch.");std::size_t k=0;
 for(int c:vc){require(c>0&&c<=64&&k+std::size_t(c)*st<=v.size(),"Invalid influences.");Row row;while(c--){int ji=v[k+jo],wi=v[k+wo];require(ji>=0&&std::size_t(ji)<x.names.size()&&wi>=0&&std::size_t(wi)<w.size()&&std::isfinite(w[wi])&&w[wi]>=0,"Invalid weight.");row[ji]+=w[wi];k+=st;}x.w.push_back(norm(row));}require(k==v.size(),"Extra weights.");return x;}
// The auxiliary source must share the exact calibrated skeleton; never assume
// body/feet/head meshes from unrelated devkits are interchangeable.
void joints_of(const Node& n,std::map<string,string>& records,const string& parent=""){
 string next=parent;
 if(n.tag=="node"&&n.a("type")=="JOINT"){
  next=n.a("id");require(!next.empty(),"Joint without ID.");auto values=nums<double>(n.need("matrix").text);
  require(values.size()==16,"Invalid joint transform.");records[next]=parent+"|"+list(values);
 }
 for(const auto& child:n.children)if(child.tag=="node")joints_of(child,records,next);
}
void merge_reference(Ref& a,const Ref& b,const Node& ar,const Node& br){
 std::map<string,string> aj,bj;joints_of(ar.need("library_visual_scenes").need("visual_scene"),aj);joints_of(br.need("library_visual_scenes").need("visual_scene"),bj);
 require(!aj.empty()&&aj==bj,"Reference skeletons differ. Use body and feet/head from the same calibrated devkit.");
 vector<int> remap;
 for(std::size_t i=0;i<b.names.size();++i){
  auto it=std::find(a.names.begin(),a.names.end(),b.names[i]);
  if(it==a.names.end()){
   require(aj.count(b.names[i])!=0,"Auxiliary joint missing from primary skeleton.");
   remap.push_back((int)a.names.size());a.names.push_back(b.names[i]);a.binds.insert(a.binds.end(),b.binds.begin()+16*i,b.binds.begin()+16*(i+1));
  }else{
   auto j=std::distance(a.names.begin(),it);remap.push_back((int)j);
   for(int k=0;k<16;k++)require(std::abs(a.binds[16*j+k]-b.binds[16*i+k])<1e-5,"Reference inverse bind matrices differ.");
  }
 }
 require(a.names.size()<=110,"Combined joint palette exceeds 110 joints.");
 int offset=(int)a.m.p.size();a.m.p.insert(a.m.p.end(),b.m.p.begin(),b.m.p.end());
 for(auto t:b.m.t){for(auto& i:t)i+=offset;a.m.t.push_back(t);}
 for(const auto& row:b.w){Row r;for(auto [j,w]:row)r[remap[j]]=w;a.w.push_back(std::move(r));}
 auto& skin=a.controller.need("skin");auto& joints=skin.need("joints");
 auto find_source=[&](const string& semantic)->Node&{auto id=input(joints,semantic).a("source").substr(1);for(auto& c:skin.children)if(c.a("id")==id)return c;throw std::runtime_error("Missing joint source.");};
 auto& names=find_source("JOINT");auto* array=names.find("Name_array");if(!array)array=names.find("IDREF_array");require(array!=nullptr,"Missing joint array.");
 array->text=list(a.names);array->attr["count"]=std::to_string(a.names.size());names.need("technique_common").need("accessor").attr["count"]=std::to_string(a.names.size());
 auto& matrices=find_source("INV_BIND_MATRIX");auto& f=matrices.need("float_array");f.text=list(a.binds);f.attr["count"]=std::to_string(a.binds.size());matrices.need("technique_common").need("accessor").attr["count"]=std::to_string(a.names.size());
}
struct Hit {double d=std::numeric_limits<double>::infinity();int t=-1;std::array<double,3>b{};};
std::array<double,3> closest(V p,V a,V b,V c){ // Ericson closest point on triangle
 V ab=b-a,ac=c-a,ap=p-a;
 if(ab.d2()*ac.d2()-ab.dot(ac)*ab.dot(ac)<=1e-24){
  std::array<V,3> points{a,b,c};std::array<double,3> best{1,0,0};double d=(p-a).d2();
  for(int i=0;i<3;i++){int j=(i+1)%3;V e=points[j]-points[i];double t=e.d2()>1e-24?std::clamp((p-points[i]).dot(e)/e.d2(),0.,1.):0.;double nd=(p-(points[i]+e*t)).d2();if(nd<d){d=nd;best={0,0,0};best[i]=1-t;best[j]=t;}}
  return best;
 }
 double d1=ab.dot(ap),d2=ac.dot(ap);if(d1<=0&&d2<=0)return{1,0,0};V bp=p-b;double d3=ab.dot(bp),d4=ac.dot(bp);if(d3>=0&&d4<=d3)return{0,1,0};
 double vc=d1*d4-d3*d2;if(vc<=0&&d1>=0&&d3<=0){double v=d1/(d1-d3);return{1-v,v,0};}V cp=p-c;double d5=ab.dot(cp),d6=ac.dot(cp);if(d6>=0&&d5<=d6)return{0,0,1};
 double vb=d5*d2-d1*d6;if(vb<=0&&d2>=0&&d6<=0){double w=d2/(d2-d6);return{1-w,0,w};}double va=d3*d6-d5*d4;if(va<=0&&d4-d3>=0&&d5-d6>=0){double w=(d4-d3)/((d4-d3)+(d5-d6));return{0,1-w,w};}
 double den=va+vb+vc;if(std::abs(den)<1e-24){double da=ap.d2(),db=bp.d2(),dc=cp.d2();return da<=db&&da<=dc?std::array<double,3>{1,0,0}:db<=dc?std::array<double,3>{0,1,0}:std::array<double,3>{0,0,1};}double v=vb/den,w=vc/den;return{1-v-w,v,w};}
struct Box {V lo{1e99,1e99,1e99},hi{-1e99,-1e99,-1e99};void add(V p){lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};}double dist(V p)const{double d=0;for(int a=0;a<3;++a){double x=std::max({lo[a]-p[a],0.,p[a]-hi[a]});d+=x*x;}return d;}};
struct BVH {struct B {Box box;int l=-1,r=-1,first=0,last=0;};const Mesh&m;vector<int> ids;vector<B> tree;
 BVH(const Mesh&mm,vector<int>i):m(mm),ids(std::move(i)){if(!ids.empty())build(0,(int)ids.size());}
 int build(int first,int last){int n=(int)tree.size();tree.emplace_back();B b;b.first=first;b.last=last;Box cent;for(int i=first;i<last;++i){auto t=m.t[ids[i]];for(int j:t)b.box.add(m.p[j]);cent.add((m.p[t[0]]+m.p[t[1]]+m.p[t[2]])*(1./3));}
 if(last-first>8){V d=cent.hi-cent.lo;int a=d.x>=d.y&&d.x>=d.z?0:d.y>=d.z?1:2;int mid=first+(last-first)/2;std::nth_element(ids.begin()+first,ids.begin()+mid,ids.begin()+last,[&](int i,int j){auto x=m.t[i],y=m.t[j];return m.p[x[0]][a]+m.p[x[1]][a]+m.p[x[2]][a]<m.p[y[0]][a]+m.p[y[1]][a]+m.p[y[2]][a];});b.l=build(first,mid);b.r=build(mid,last);}tree[n]=b;return n;}
 void query(int n,V p,Hit&h)const{auto&b=tree[n];if(b.box.dist(p)>h.d)return;if(b.l>=0){int l=b.l,r=b.r;if(tree[l].box.dist(p)>tree[r].box.dist(p))std::swap(l,r);query(l,p,h);query(r,p,h);return;}for(int k=b.first;k<b.last;++k){int id=ids[k];auto t=m.t[id];auto s=closest(p,m.p[t[0]],m.p[t[1]],m.p[t[2]]);V q=m.p[t[0]]*s[0]+m.p[t[1]]*s[1]+m.p[t[2]]*s[2];double d=(p-q).d2();if(d<h.d){h.d=d;h.t=id;h.b=s;}}}
 Hit query(V p)const{Hit h;if(!tree.empty())query(0,p,h);return h;}
};
int side(const string&n){static const std::set<string> l={"mHipLeft","mKneeLeft","mAnkleLeft","mFootLeft","mToeLeft","L_UPPER_LEG","L_LOWER_LEG","L_FOOT"};static const std::set<string> r={"mHipRight","mKneeRight","mAnkleRight","mFootRight","mToeRight","R_UPPER_LEG","R_LOWER_LEG","R_FOOT"};return l.count(n)?1:r.count(n)?-1:0;}
double weight_side(const Row&r,const vector<string>&n,int s){double a=0;for(auto p:r)if(side(n[p.first])==s)a+=p.second;return a;}
Row sample(const Ref&r,const Hit&h,int s){require(h.t>=0,"No matching reference surface.");Row row;auto t=r.m.t[h.t];for(int c=0;c<3;c++)for(auto p:r.w[t[c]])if(!s||side(r.names[p.first])!=-s)row[p.first]+=p.second*h.b[c];return norm(row);}
vector<double> geodesic(const Mesh&m,const vector<int>&seeds){vector<vector<std::pair<int,double>>> adj(m.p.size());for(auto t:m.t)for(int k=0;k<3;++k){int i=t[k],j=t[(k+1)%3];double d=std::max(1e-9,std::sqrt((m.p[i]-m.p[j]).d2()));adj[i].push_back({j,d});adj[j].push_back({i,d});}using P=std::pair<double,int>;std::priority_queue<P,vector<P>,std::greater<P>>q;vector<double>d(m.p.size(),1e99);for(int i:seeds){d[i]=0;q.push({0,i});}while(!q.empty()){auto [v,i]=q.top();q.pop();if(v!=d[i])continue;for(auto [j,w]:adj[i])if(v+w<d[j]){d[j]=v+w;q.push({d[j],j});}}return d;}
using Mat=std::array<double,16>;
struct StressFrame {vector<Mat> palette;vector<V> body, garment;};
struct Anchor {int t=-1;std::array<double,3> b{};int side=0;};
struct Contact {V target,normal;double clearance{};bool valid=false;};
V unit(V v){double d=std::sqrt(v.d2());return d>1e-12?v*(1./d):V{};}
Mat palette_matrix(const Ref& r,std::size_t j,const Pose& pose){
 auto it=pose.find(r.names[j]);require(it!=pose.end(),"Captured pose does not contain every reference joint.");
 const auto& w=it->second;Mat out{};
 // Exactly the matrix order used by LLDAELoader and LLSkinningUtil:
 // transpose the COLLADA array to LLMatrix4, then inverse-bind * world.
 for(int i=0;i<4;i++)for(int k=0;k<4;k++)for(int l=0;l<4;l++)out[i*4+k]+=r.binds[16*j+i+l*4]*w[l*4+k];
 for(double x:out){require(std::isfinite(x),"Invalid captured pose matrix.");}
 return out;
}
V skin_point(V p,const Row& row,const vector<Mat>& matrices){
 V s{};for(auto [j,w]:row){auto& m=matrices[j];s=s+V{p.x*m[0]+p.y*m[4]+p.z*m[8]+m[12],p.x*m[1]+p.y*m[5]+p.z*m[9]+m[13],p.x*m[2]+p.y*m[6]+p.z*m[10]+m[14]}*w;}return s;
}
Contact contact_at(const Ref& r,const Anchor& a,V p,const StressFrame& f){
 auto t=r.m.t[a.t];auto x=r.m.p[t[0]],y=r.m.p[t[1]],z=r.m.p[t[2]];
 V u=unit(y-x),n=unit((y-x).cross(z-x)),v=n.cross(u);if(n.d2()<.5)return {};
 V q=x*a.b[0]+y*a.b[1]+z*a.b[2],d=p-q;
 double clearance=d.dot(n);if(std::abs(clearance)<.00025||d.d2()>.1*.1)return {};
 auto X=f.body[t[0]],Y=f.body[t[1]],Z=f.body[t[2]];V U=unit(Y-X),N=unit((Y-X).cross(Z-X)),W=N.cross(U);if(N.d2()<.5)return {};
 V Q=X*a.b[0]+Y*a.b[1]+Z*a.b[2];
 return {Q+U*d.dot(u)+W*d.dot(v)+N*clearance,N*(clearance>0?1.:-1.),std::abs(clearance),true};
}
double contact_error(V p,const Contact& c){
 if(!c.valid)return 0.;
 // Relative clearance loss and distortion, not a closed-volume collision claim.
 double loss=std::max(0.,-(p-c.target).dot(c.normal));
 return (p-c.target).d2()+6.*loss*loss;
}
bool clearance_warning(V p,const Contact& c){return c.valid&&(p-c.target).dot(c.normal)<-std::max(.001,c.clearance);}
double weight_delta(const Row&a,const Row&b){double d=0;for(auto [j,w]:a){auto it=b.find(j);d+=std::abs(w-(it==b.end()?0.:it->second));}for(auto [j,w]:b)if(!a.count(j))d+=w;return d;}
void optimize_poses(const Ref&r,const Mesh&g,const vector<Anchor>& anchors,vector<Row>& rows,const vector<Pose>& poses,Result& result){
 if(poses.empty())return;
 require(poses.size()<=8,"Capture at most eight poses.");
 vector<StressFrame> frames;for(const auto& pose:poses){StressFrame f;for(std::size_t j=0;j<r.names.size();++j)f.palette.push_back(palette_matrix(r,j,pose));for(std::size_t i=0;i<r.m.p.size();++i)f.body.push_back(skin_point(r.m.p[i],r.w[i],f.palette));for(std::size_t i=0;i<g.p.size();++i)f.garment.push_back(skin_point(g.p[i],rows[i],f.palette));frames.push_back(std::move(f));}
 result.poses=frames.size();
 vector<vector<int>> adj(g.p.size());for(auto t:g.t)for(int k=0;k<3;k++){adj[t[k]].push_back(t[(k+1)%3]);adj[t[(k+1)%3]].push_back(t[k]);}
 for(auto& n:adj){std::sort(n.begin(),n.end());n.erase(std::unique(n.begin(),n.end()),n.end());}
 vector<vector<Contact>> contacts;for(auto& f:frames){vector<Contact> a;for(std::size_t i=0;i<g.p.size();++i)a.push_back(contact_at(r,anchors[i],g.p[i],f));contacts.push_back(std::move(a));}
 auto warnings=[&](){std::size_t n=0;for(std::size_t i=0;i<g.p.size();i++){bool bad=false;for(std::size_t k=0;k<frames.size();k++)bad|=clearance_warning(frames[k].garment[i],contacts[k][i]);if(bad)n++;}return n;};
 result.clearance_before=warnings();auto original=rows;vector<bool> changed(rows.size());
 for(int pass=0;pass<2;pass++)for(std::size_t i=0;i<rows.size();i++){
  bool bad=false;for(std::size_t k=0;k<frames.size();k++)bad|=clearance_warning(frames[k].garment[i],contacts[k][i]);if(!bad||adj[i].empty())continue;
  double baseline=0;for(std::size_t k=0;k<frames.size();k++)baseline+=contact_error(frames[k].garment[i],contacts[k][i]);
  double best=baseline;Row bestrow=rows[i];int side_id=anchors[i].side;std::size_t tried=0;
  bool original_warn=true;
  for(int j:adj[i]){
   if(++tried>12)break;
   if(side_id&&anchors[j].side!=side_id)continue;
   for(double alpha:{.25,.5,.75}){
    Row cand;for(auto [b,w]:rows[i])cand[b]+=(1-alpha)*w;for(auto [b,w]:rows[j])if(!side_id||side(r.names[b])!=-side_id)cand[b]+=alpha*w;cand=norm(cand);
    if(side_id&&weight_side(cand,r.names,-side_id)>1e-8)continue;
    double score=0;bool safe=true,still_bad=false;
    for(std::size_t k=0;k<frames.size()&&safe;k++){
     auto& f=frames[k];V q=skin_point(g.p[i],cand,f.palette);auto& co=contacts[k][i];
     double olderr=contact_error(f.garment[i],co),newerr=contact_error(q,co);
     if(newerr>olderr+1e-9||(!clearance_warning(f.garment[i],co)&&clearance_warning(q,co))){safe=false;break;}
     still_bad|=clearance_warning(q,co);score+=newerr;
     for(int nb:adj[i]){double rest=std::sqrt((g.p[i]-g.p[nb]).d2());double oldlen=std::sqrt((f.garment[i]-f.garment[nb]).d2()),newlen=std::sqrt((q-f.garment[nb]).d2());
      if(std::abs(newlen-rest)>std::abs(oldlen-rest)+std::max(.0005,rest*.05)){safe=false;break;}}
    }
    score+=.000002*weight_delta(original[i],cand);
    if(safe&&score<best-1e-10&&(!still_bad||original_warn)){best=score;bestrow=std::move(cand);original_warn=still_bad;}
   }
  }
  if(best<baseline-1e-10){rows[i]=bestrow;changed[i]=true;for(auto& f:frames)f.garment[i]=skin_point(g.p[i],rows[i],f.palette);}
 }
 result.clearance_after=warnings();
 if(result.clearance_after>result.clearance_before){rows=std::move(original);result.clearance_after=result.clearance_before;return;}
 result.corrected=std::count(changed.begin(),changed.end(),true);
}
void strip_instances(Node&n){n.children.erase(std::remove_if(n.children.begin(),n.children.end(),[](const Node&c){return c.tag.rfind("instance_",0)==0;}),n.children.end());for(auto&c:n.children)if(c.tag=="node")strip_instances(c);}
const Node* model(const Node&n,string id){for(auto&c:n.children){if(c.tag=="instance_geometry"&&c.a("url")=="#"+id)return &n;if(c.tag=="instance_controller"&&c.a("url")=="#"+id)return &n;if(c.tag=="node")if(auto*p=model(c,id))return p;}return nullptr;}
const Node* instance(const Node&n){if(auto*p=n.find("instance_controller"))return p;return n.find("instance_geometry");}
void assert_identity_path(const Node&n,const Node*target,bool& found){if(&n==target){found=true;}else{for(auto&c:n.children)if(c.tag=="node"){assert_identity_path(c,target,found);if(found)break;}}
 if(found){for(auto&c:n.children){if(c.tag=="matrix")identity(c);else require(c.tag!="translate"&&c.tag!="rotate"&&c.tag!="scale"&&c.tag!="skew","Unsupported garment node transform.");}}}
Node make(string t,std::map<string,string>a={},string x={}){return{std::move(t),std::move(x),std::move(a),{}};}
void replace(Node&n,Node v){if(auto*p=n.find(v.tag))*p=std::move(v);else n.children.push_back(std::move(v));}
void validate_ids(const Node& n,std::set<string>& ids){
 auto id=n.a("id");if(!id.empty())require(ids.insert(id).second,"Duplicate XML ID in generated DAE.");
 for(auto& child:n.children)validate_ids(child,ids);
}
void output(Node&dst,const Node&src,const Ref&r,const Mesh&g,const vector<Row>&rows,const string&path){
 auto&sc=dst.need("library_visual_scenes").need("visual_scene");const Node*modelnode=nullptr;
 if(auto*cs=dst.find("library_controllers")){only_one(*cs,"controller");auto&c=cs->need("controller");identity(c.need("skin").need("bind_shape_matrix"));modelnode=model(sc,c.a("id"));}
 else modelnode=model(sc,g.id);
 require(modelnode!=nullptr,"Garment instance not found in visual scene.");bool found=false;assert_identity_path(sc,modelnode,found);require(found,"Invalid model instance.");
 const Node* inst=instance(*modelnode);require(inst!=nullptr,"Missing garment instance.");Node garment_instance=*inst;garment_instance.tag="instance_controller";garment_instance.attr["url"]="#SmartRigController";garment_instance.children.erase(std::remove_if(garment_instance.children.begin(),garment_instance.children.end(),[](const Node&c){return c.tag=="skeleton";}),garment_instance.children.end());
 auto&source_scene=src.need("library_visual_scenes").need("visual_scene");auto*sm=model(source_scene,r.controller.a("id"));require(sm!=nullptr,"Reference controller instance missing.");bool source_found=false;assert_identity_path(source_scene,sm,source_found);require(source_found,"Reference instance transform invalid.");auto*si=instance(*sm);require(si&&si->find("skeleton"),"Reference skeleton not specified.");garment_instance.children.insert(garment_instance.children.begin(),*si->find("skeleton"));
 Node scene=source_scene;scene.attr["id"]=sc.a("id");scene.attr["name"]="SmartRig Scene";strip_instances(scene);Node gn=make("node",{{"id","SmartRigGarment"},{"name","SmartRigGarment"},{"type","NODE"}});gn.children.push_back(garment_instance);scene.children.push_back(gn);sc=std::move(scene);
 Node controller=r.controller;controller.attr["id"]="SmartRigController";auto&skin=controller.need("skin");skin.attr["source"]="#"+g.id;auto&vw=skin.need("vertex_weights");
 string oldid=input(vw,"WEIGHT").a("source").substr(1);auto it=std::find_if(skin.children.begin(),skin.children.end(),[&](Node&n){return n.a("id")==oldid;});require(it!=skin.children.end(),"Missing weights source");auto&arr=it->need("float_array");auto&access=it->need("technique_common").need("accessor");
 vector<int> counts,pairs;vector<double> vals;for(auto&row:rows){counts.push_back((int)row.size());for(auto [j,w]:row){pairs.push_back(j);pairs.push_back((int)vals.size());vals.push_back(w);}}
 arr.text=list(vals);arr.attr["count"]=std::to_string(vals.size());access.attr["count"]=std::to_string(vals.size());access.attr["stride"]="1";
 string ji=input(vw,"JOINT").a("source");vw.children.clear();vw.attr["count"]=std::to_string(rows.size());vw.children.push_back(make("input",{{"semantic","JOINT"},{"source",ji},{"offset","0"}}));vw.children.push_back(make("input",{{"semantic","WEIGHT"},{"source","#"+oldid},{"offset","1"}}));vw.children.push_back(make("vcount",{},list(counts)));vw.children.push_back(make("v",{},list(pairs)));
 Node lib=make("library_controllers");lib.children.push_back(std::move(controller));replace(dst,std::move(lib));std::set<string> ids;validate_ids(dst,ids);
 // Preserve all geometry/material/UV nodes from garment, never overwrite input.
 auto p=std::filesystem::u8path(path);require(!std::filesystem::exists(p),"Output exists. Choose a new filename.");
 auto tmp=p;tmp+=".tmp";require(!std::filesystem::exists(tmp),"Temporary output exists.");
 try{std::ofstream f(tmp,std::ios::binary);require(bool(f),"Cannot write output.");f<<"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";write(f,dst);f.close();require(bool(f),"Output write failed.");std::filesystem::rename(tmp,p);}catch(...){std::error_code e;std::filesystem::remove(tmp,e);throw;}
}
}
Result rig_dae(const string&reference_path,const string&garment_path,const string&out,bool separate_legs,const string& additional_reference,const vector<Pose>& poses){
 require(reference_path!=garment_path&&out!=reference_path&&out!=garment_path,"Use distinct files.");
 auto sr=Parser{}.parse(reference_path);auto gr=Parser{}.parse(garment_path);auto ref=reference(sr);auto g=mesh(gr);
 if(!additional_reference.empty()){require(additional_reference!=garment_path&&additional_reference!=reference_path&&additional_reference!=out,"Use distinct auxiliary reference.");auto extra=Parser{}.parse(additional_reference);auto r2=reference(extra);merge_reference(ref,r2,sr,extra);}
 vector<int> all(ref.m.t.size()),l,r;std::iota(all.begin(),all.end(),0);V lc{},rc{};double nl=0,nr=0;double hip=-1e99;
 for(std::size_t i=0;i<ref.w.size();i++){double lw=weight_side(ref.w[i],ref.names,1),rw=weight_side(ref.w[i],ref.names,-1);if(lw>.55&&rw<.05){lc=lc+ref.m.p[i];nl++;hip=std::max(hip,ref.m.p[i].z);}if(rw>.55&&lw<.05){rc=rc+ref.m.p[i];nr++;hip=std::max(hip,ref.m.p[i].z);}}
 for(int i:all){auto t=ref.m.t[i];double lw=0,rw=0;for(int j:t){lw+=weight_side(ref.w[j],ref.names,1);rw+=weight_side(ref.w[j],ref.names,-1);}if(lw>.05&&rw<.03)l.push_back(i);if(rw>.05&&lw<.03)r.push_back(i);}
 BVH any(ref.m,all),left(ref.m,l),right(ref.m,r);vector<double> dl,dr;V axis{},center{};double band=.02;
 if(separate_legs){require(nl>0&&nr>0&&!l.empty()&&!r.empty(),"Cannot identify two weighted leg reference regions.");lc=lc*(1/nl);rc=rc*(1/nr);center=(lc+rc)*.5;axis=lc-rc;axis.z=0;double width=std::sqrt(axis.d2());require(width>.02,"Reference sides ambiguous.");axis=axis*(1/width);band=std::max(.005,width*.08);double lowest=1e99;for(auto p:g.p)lowest=std::min(lowest,p.z);double cutoff=lowest+std::max(.04,(hip-lowest)*.22);vector<int> ls,rs;for(std::size_t i=0;i<g.p.size();++i)if(g.p[i].z<=cutoff){double x=(g.p[i]-center).dot(axis);if(x>band)ls.push_back((int)i);else if(x<-band)rs.push_back((int)i);}require(!ls.empty()&&!rs.empty(),"Could not identify two separated garment regions. Use general for non-bifurcated garments.");dl=geodesic(g,ls);dr=geodesic(g,rs);}
 vector<Row> rows;vector<Anchor> anchors;Result res;res.vertices=g.p.size();
 for(std::size_t i=0;i<g.p.size();++i){auto p=g.p[i];auto h=any.query(p);int s=0;if(separate_legs&&p.z<hip-.015){double x=(p-center).dot(axis);if(dl[i]<dr[i]-band)s=1;else if(dr[i]<dl[i]-band)s=-1;else if(x>band*1.5)s=1;else if(x<-band*1.5)s=-1;if(s){auto alt=s==1?left.query(p):right.query(p);require(alt.t>=0,"Missing correct-side surface.");h=alt;}}
 require(h.d<.25*.25,"Garment is too far from the reference; correct the alignment.");res.max_distance=std::max(res.max_distance,std::sqrt(h.d));auto row=sample(ref,h,s);if(s==1)res.left++;else if(s==-1)res.right++;else res.center++;if(s&&weight_side(row,ref.names,-s)>1e-8)res.cross++;res.max_weights=std::max(res.max_weights,row.size());rows.push_back(std::move(row));anchors.push_back({h.t,h.b,s});}
 require(res.cross==0,"Cross-leg weights detected. No result written.");optimize_poses(ref,g,anchors,rows,poses,res);res.max_weights=0;for(auto& row:rows)res.max_weights=std::max(res.max_weights,row.size());output(gr,sr,ref,g,rows,out);return res;
}
}
