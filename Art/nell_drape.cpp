// SI units throughout. Each material point is integrated in world space.
// Only the scalp, comb and body contacts are kinematic. The exported values
// are in the moving head frame so Blender can skin them normally.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <vector>
using std::sqrt;
struct V {
    double x=0,y=0,z=0;
    V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    V operator*(double a)const{return {x*a,y*a,z*a};}
    double dot(V b)const{return x*b.x+y*b.y+z*b.z;}
    double length()const{return sqrt(dot(*this));}
    V unit()const{return (*this)*(1/std::max(1.e-12,length()));}
};
struct Pose {
    V x,y,z,centre;
    V rotate(V a)const{return x*a.x+y*a.y+z*a.z;}
    V world(V a)const{return centre+rotate(a);}
    V local(V a)const{a=a-centre;return {x.dot(a),y.dot(a),z.dot(a)};}
    Pose mix(const Pose& b,double t)const{
        auto lerp=[t](V u,V v){return u+(v-u)*t;};
        return {lerp(x,b.x).unit(),lerp(y,b.y).unit(),lerp(z,b.z).unit(),lerp(centre,b.centre)};
    }
};
double scalar(){
    double f;
    if(std::fread(&f,8,1,stdin)!=1 || !std::isfinite(f))throw std::runtime_error("Bad simulation input");
    return f;
}
V point(){return {scalar(),scalar(),scalar()};}
double ease(double a){a=std::clamp(a,0.,1.);return a*a*(3-2*a);}
struct Sample {
    V p,v,old,rest,target,curve,friction,edge;
    double r=0,ds=0,arc=0,mass=0,inv=0,free=0,stiff=0,air=0,alpha=0,rhs=0;
    bool hit=false;
};
struct Volume {
    int bone;
    V offset, radii;
    Pose frame,last;
    void fit(const Pose& p){
        last=frame;
        frame=p;frame.centre=p.world(offset);
    }
    void project(Sample &a, double dt)const{
        V q=frame.local(a.p);
        V r=radii+V{1,1,1}*std::min(a.r*.64+.0006,.012);
        if(std::abs(q.x)>r.x||std::abs(q.y)>r.y||std::abs(q.z)>r.z)return;
        V grad{q.x/(r.x*r.x),q.y/(r.y*r.y),q.z/(r.z*r.z)};
        double f=q.dot(grad);
        if(f>=1)return;
        // Slide on the deformed volume. Preserve the surface velocity at contact.
        V n=grad.unit();
        double advance=std::min(.006,(1-f)/std::max(1.e-5,2*grad.length()));
        a.p=a.p+frame.rotate(n)*advance;
        a.friction=(frame.world(q)-last.world(q))*(1./dt);
        a.hit=true;
    }
};
struct Strand {
    std::vector<Sample> pt;
    int n,pin,end,kind;
    double span,phase,fluid,soft,curvature;
    Strand(double wet,double memory,double thickness,double loading){
        n=int(scalar());pin=int(scalar());end=n-int(scalar());kind=int(scalar());
        if(n>128||n<4||pin<2||end<=pin||end>n)throw std::runtime_error("Invalid guide");
        pt.resize(n);span=0;
        for(int i=0;i<n;i++){
            auto& a=pt[i];a.rest=point();a.r=scalar();
            if(i)a.ds=(a.rest-pt[i-1].rest).length();
            if(i>=pin)span+=a.ds;
            a.arc=span;
        }
        span=std::max(.006,pt[end-1].arc);
        V base=pt[pin-1].rest;
        phase=base.y*22+base.x*11+base.z*5;
        // A broad bundle is many fibres. Its width sets exposure and clearance,
        // not the elastic modulus of an imaginary centimetre-wide shaft.
        fluid=1+wet*.52;
        soft=.045+span;
        curvature=std::clamp(.82*memory/loading,.2,1.35);
        for(int i=0;i<n;i++){
            auto& a=pt[i];
            double u=std::clamp(a.arc/span,0.,1.);
            double radius=a.r>.00055 ? (.000045+.000012*std::min(1.,a.r/.012)) : std::clamp(a.r,.000018,.000082);
            double gauge=radius*thickness/.000045;
            // Section area sets dry mass. Water adds inertia but no dry rigidity.
            double section=gauge*gauge;
            a.mass=std::max(.0001,a.ds)*section*fluid*loading;
            a.inv=i>=pin&&i<end?1./a.mass:0.;
            a.free=ease(a.arc/std::min(.085,span*.52));
            a.air=(a.r>.00055?1.05:1.65)/std::max(.48,gauge*fluid*loading);
            // Flexural stiffness grows with the fourth power of radius. Above
            // a curl-scale limit, bundle slip dominates further thickening.
            double bend=std::clamp(section*section/(section*fluid*loading),.36,1.85);
            double gain=kind==3?5.4:kind==4?3.4:kind==2?2.2:1.;
            a.stiff=memory*gain*std::clamp(6.5/(soft*soft),19.,640.)*(.62+.38*bend);
            a.stiff*=.36+2.2*(1-u)*(1-u);
            if(i>=pin&&i<end&&i+1<n){
                double t=a.ds/std::max(1e-9,a.ds+pt[i+1].ds);
                a.curve=a.rest-(pt[i-1].rest*(1-t)+pt[i+1].rest*t);
            }
        }
    }
    // Solve the full chain tension at once. The Jacobian of segment lengths
    // gives a tridiagonal system. Corrections move both ends by inverse mass.
    void tension(){
        for(int i=pin;i<std::min(n,end+1);i++){
            auto& a=pt[i];auto& b=pt[i-1];
            V diff=a.p-b.p;
            double l=std::max(1.e-10,diff.length());
            a.edge=diff*(1/l);
            double off=-b.inv*a.edge.dot(b.edge);
            double diag=std::max(1e-9,(a.inv+b.inv)*1.000003-off*off*b.alpha);
            a.alpha=1/diag;
            a.rhs=(a.ds-l-off*b.rhs)*a.alpha;
        }
        double lambda=0;
        for(int i=std::min(end,n-1);i>=pin;i--){
            auto &a=pt[i];auto &b=pt[i-1];
            lambda=a.rhs+(i>=end||i+1==n?0:a.inv*a.edge.dot(pt[i+1].edge)*a.alpha*lambda);
            a.p=a.p+a.edge*(lambda*a.inv);
            b.p=b.p-a.edge*(lambda*b.inv);
        }
    }
    void step(const Pose& head,const std::vector<Volume>& volumes,V gravity,double dt,
              double time,double wind,double drag,double load){
        for(int i=0;i<n;i++){
            auto& a=pt[i];a.old=a.p;a.hit=false;
            a.target=head.world(a.rest);
            if(!a.inv)a.p=a.target;
        }
        for(int i=pin;i<end;i++){
            auto& a=pt[i];
            V tangent=(pt[std::min(i+1,n-1)].old-pt[i-1].old).unit();
            double u=a.arc/span;
            // Time-varying draft is optional. Even with zero wind, the
            // air that the filament moves through resists transverse motion.
            double gust=.76+.32*std::sin(3.6*time+phase-.9*u)+.17*std::sin(7.1*time+phase-2.8*u);
            V air=V{-.64,.76,.10}*(wind*gust)-a.v;
            V axial=tangent*air.dot(tangent);
            V cross=air-axial;
            V resistance=(cross*(2.2+4.*cross.length())+axial*.64)*(a.air*drag);
            V elastic=(a.target-a.p)*a.stiff;
            // Preserve the local bend through a change of direction. Keep
            // some shape near a pin, release the supported length to gravity.
            if(i+1<n){
                double t=a.ds/std::max(1e-9,a.ds+pt[i+1].ds);
                V mid=pt[i-1].old*(1-t)+pt[i+1].old*t;
                // Use a rest bend with the slow, wind-swept component removed.
                // It preserves the alternating bends of the original sculpt.
                double curl=1.+curvature*(kind==0?1.12:kind==1?1.45:kind==6?.72:0.);
                V localBend=mid+head.rotate(a.curve)*curl-a.p;
                elastic=elastic+localBend*std::min(7800.*curvature,.42/(dt*dt));
            }
            V acc=gravity*load+resistance+elastic;
            a.v=a.v+acc*dt;
            a.p=a.old+a.v*dt;
        }
        for(int rep=0;rep<7;rep++){
            tension();
            if(rep<4)for(int i=pin;i<end;i++){
                auto &a=pt[i];
                if(a.free<.02||kind==3)continue;
                for(const auto& v:volumes)v.project(a,dt);
            }
        }
        for(int i=0;i<n;i++){
            auto& a=pt[i];a.v=(a.p-a.old)*(1/dt);
            if(a.hit)a.v=a.v+(a.friction-a.v)*(.16+.08*(fluid-1));
        }
        // Internal viscosity opposes relative velocity, not movement in the world.
        for(int i=pin;i<end;i++){
            auto& a=pt[i];
            V v=(pt[i-1].v+pt[std::min(i+1,n-1)].v)*.5;
            a.v=a.v+(v-a.v)*std::min(.52,dt*(24+8*fluid)*drag);
        }
    }
};
int main()try{
    int count=int(scalar()), frames=int(scalar()), sub=int(scalar());
    double dt=scalar()/sub,wet=scalar(),wind=scalar(),drag=scalar(),memory=scalar(),thickness=scalar(),weight=scalar(),load=scalar();
    V gravity=point();
    int nb=int(scalar()),nv=int(scalar());
    std::vector<Volume> volumes;
    for(int j=0;j<nv;j++)volumes.push_back({int(scalar()),point(),point(),{},{}});
    std::vector<Pose> poses;
    for(int i=0;i<frames*nb;i++)poses.push_back({point(),point(),point(),point()});
    std::vector<Strand> hair;
    for(int i=0;i<count;i++)hair.emplace_back(wet,memory,thickness,weight);
    for(auto& g:hair)for(auto& a:g.pt)a.p=poses[0].world(a.rest);
    for(auto& v:volumes)v.fit(poses.at(v.bone));
    double maxErr=0,maxStep=0;long hits=0;
    for(int f=-int(1.65/(dt*sub));f<frames;f++){
        for(int j=1;j<=sub;j++){
            auto pose=[&](int id){return poses[std::max(0,f-1)*nb+id].mix(poses[std::max(0,f)*nb+id],double(j)/sub);};
            for(auto& v:volumes)v.fit(pose(v.bone));
            Pose head=pose(0);
            for(auto& g:hair)g.step(head,volumes,gravity,dt,((f-1)*sub+j)*dt,wind,drag,load);
        }
        if(f<0)continue;
        for(auto& g:hair)for(int i=0;i<g.n;i++){
            auto& a=g.pt[i];V q=poses[f*nb].local(a.p);
            if(!std::isfinite(q.length())||q.length()>1.5)throw std::runtime_error("Unstable strand");
            if(i)maxErr=std::max(maxErr,std::abs((a.p-g.pt[i-1].p).length()-a.ds));
            maxStep=std::max(maxStep,(a.p-a.old).length());
            hits+=a.hit;
            std::fwrite(&q,sizeof(V),1,stdout);
        }
    }
    std::fprintf(stderr,"Drape: %d strands, max segment error %.6f mm, peak substep %.3f mm, %ld contacting stations\n",count,1e3*maxErr,1e3*maxStep,hits);
    return 0;
}catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
