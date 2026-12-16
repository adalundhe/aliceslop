// Place the weather layers on an editable, surveyed Maya chart. All
// lettering and defects travel with the sign when it is moved or re-lit.
#include "Finish.hpp"
#include "Encode.hpp"
#include <maya/MArgList.h>
#include <maya/MFnPlugin.h>
#include <maya/MPxCommand.h>
#include <maya/MGlobal.h>
#include <filesystem>
#include <cstdio>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <string>
#include <fstream>

namespace orra::sign {
using namespace orra::print;
namespace fs=std::filesystem;
static void arrayU32(Bytes& p,uint32_t x){
    p.push_back(Byte(x>>24));p.push_back(Byte(x>>16));p.push_back(Byte(x>>8));p.push_back(Byte(x));
}
static void component(Bytes& p,const char type[5],const Bytes& x){
    arrayU32(p,uint32_t(x.size()));
    size_t before=p.size();
    p.insert(p.end(),type,type+4);
    p.insert(p.end(),x.begin(),x.end());
    arrayU32(p,checksum(&p[before],4+x.size()));
}
static void save(const fs::path& path,const Bytes& data){
    auto working=fs::path(path.string()+".pending");
    require(!fs::exists(path)&&!fs::exists(working),"A sign plate already exists");
    std::ofstream f(working,std::ios::binary);
    f.write(reinterpret_cast<const char*>(data.data()),data.size());
    f.close();require(bool(f),"Chart write failed");
    fs::rename(working,path);
}
static void png(const fs::path& p,int w,int h,const Bytes& img,int channels,bool srgb){
    require(channels==3||channels==4,"Colour planes");
    Bytes out={137,80,78,71,13,10,26,10},head;
    arrayU32(head,U(w));arrayU32(head,U(h));
    head.insert(head.end(),{8,Byte(channels==3?2:6),0,0,0});
    component(out,"IHDR",head);
    if(srgb)component(out,"sRGB",Bytes{0});
    size_t stride=size_t(w)*channels;
    Bytes rows((stride+1)*h);
    for(int y=0;y<h;y++){
        auto* row=&rows[size_t(h-y-1)*(stride+1)];
        row[0]=1;
        auto* raw=&img[size_t(y)*stride];
        for(size_t k=0;k<stride;k++)row[k+1]=Byte(raw[k]-(k>=size_t(channels)?raw[k-channels]:0));
    }
    uLongf room=compressBound(rows.size());Bytes deflate(room);
    require(compress2(deflate.data(),&room,rows.data(),rows.size(),2)==Z_OK,"PNG output");
    deflate.resize(room);
    component(out,"IDAT",deflate);component(out,"IEND",{});save(p,out);
}
static RGB colour(std::istream& in){
    std::string u;in>>u;
    require(u.size()==6&&u.find_first_not_of("0123456789ABCDEFabcdef")==std::string::npos,"Colour specification");
    auto tr=[&u](int p){
        float z=std::stoul(u.substr(p,2),nullptr,16)/255.f;
        return z<.04045f?z/12.92f:std::pow((z+.055f)/1.055f,2.4f);
    };
    return {tr(0),tr(2),tr(4)};
}
static Byte quant(float v){
    return Byte(clip(v)*255.f+.5f);
}
static Byte gamma(float l){
    return quant(l<.0031308f?12.92f*l:1.055f*std::pow(l,1.f/2.4f)-.055f);
}
static int amount(std::istream& in,int limit){
    int count=-1;in>>count;
    require(in&&count>=0&&count<=limit,"Invalid chart count");
    return count;
}
static vector<Point> points(std::istream& f,int minimum){
    int n=amount(f,32768);
    require(n>=minimum,"Incomplete outline");
    vector<Point> line(n);
    for(auto& p:line){
        f>>p.x>>p.y;
        require(f&&std::isfinite(p.x+p.y)&&abs(p.x)<2048&&abs(p.y)<2048,"Bad spline station");
    }
    return line;
}
static void readStudy(const fs::path& src,Study& s,Info& info){
    std::ifstream in(src);std::string version,id;
    in>>version>>id>>s.w>>s.h>>s.width>>s.height>>info.depthCm;
    require(version=="SIGN4"&&id.size()==32&&id.find_first_not_of("0123456789abcdef")==std::string::npos,"Unknown chart");
    for(int i=0;i<16;i++)info.id[i]=Byte(std::stoul(id.substr(2*i,2),nullptr,16));
    info.width=s.w;info.height=s.h;info.widthCm=s.width;info.heightCm=s.height;
    require(valid(info) && s.w>=512&&s.h>=256&&size_t(s.w)*s.h<=size_t(4096)*4096,"Invalid plate size");
    auto& q=s.finish;
    in>>q.seed>>q.weather>>q.handling>>q.smoke>>q.tool>>q.maintenance>>q.wetting>>q.faceUp>>q.support>>q.ink>>q.alloy>>q.relettered;
    for(float v:{q.weather,q.handling,q.smoke,q.tool,q.maintenance,q.wetting,q.faceUp})require(v>=0&&v<=1,"Unbounded exposure");
    require(q.support>=0&&q.support<=11&&q.ink>=0&&q.ink<8 && (mounted(q) ? q.alloy>=1&&q.alloy<=4 : q.alloy==0),"Unassigned material");
    q.base=colour(in);q.under=colour(in);q.shade=colour(in);q.keyline=colour(in);q.legend=colour(in);q.ornament=colour(in);
    s.pieces.resize(amount(in,96));require(!s.pieces.empty(),"Missing mounting surface");
    for(auto& p:s.pieces){
        in>>p.left>>p.bottom>>p.right>>p.top>>p.key>>p.grain>>p.quarters;
        require(in&&p.left<p.right&&p.bottom<p.top,"Invalid blank");
        p.lower=points(in,0);p.upper=points(in,0);
    }
    s.iron.resize(amount(in,512));
    for(auto& v:s.iron){
        in>>v.x>>v.y>>v.radius>>v.metal;
        require(in&&v.radius>0&&v.radius<32.f&&std::isfinite(v.x+v.y),"Invalid fixing");
    }
    for(int k=0;k<NumberOfPasses;k++){
        const int count=amount(in,16384);
        vector<Stroke> shape(count);
        for(auto& p:shape){
            p.cut=amount(in,1);
            p.line=points(in,3);
        }
        s.masks[k].registerMask(s.w,s.h,s.width,s.height,shape,k!=Former?.5f:0.f);
    }
    std::string done;
    in>>done;require(done=="sealed"&&!(in>>version),"Incomplete sign");
}
// Keep optical metal coverage separate from chart holes. Bind the
// compressed channel to the exact saved stock, including its relief.
static void foil(const fs::path& file,const Bytes& mask,const Bytes& stock,uint32_t slot){
    const size_t count=mask.size()/4;
    Bytes metal(count);
    for(size_t k=0;k<count;++k)metal[k]=mask[4*k];
    uLongf room=compressBound(count);
    constexpr size_t prefix=20;
    Bytes wire(prefix+room);
    require(compress2(wire.data()+prefix,&room,metal.data(),count,2)==Z_OK,"Packing metal");
    const uint32_t header[]={0x324c4f46U,slot,U(count),checksum(stock.data(),stock.size()),checksum(metal.data(),count)};
    static_assert(sizeof(header)==prefix);
    std::memcpy(wire.data(),header,prefix);
    wire.resize(prefix+room);
    save(file,wire);
}
static std::string paint(const fs::path& src,const fs::path& out){
    auto start=std::chrono::steady_clock::now();
    Study s;Info info{};
    readStudy(src,s,info);
    require(fs::is_directory(out)&&!fs::exists(out/"sheet.pnt"),"Existing destination");
    const size_t n=size_t(s.w)*s.h;
    Bytes pixels(planes*n),albedo(3*n),relief(4*n),response(4*n);
    const bool raised=mounted(s.finish);
    Bytes face,ground,patina;
    Weathering streak(s);
    if(raised){face.resize(3*n);ground.resize(4*n);patina.resize(4*n);}
    long long work=0,flaked=0;
    long long bare=0,ink=0,lost=0,rust=0;
    float zmin=1.f,zmax=0.f;
    for(int y=s.h-1;y>=0;y--)for(int x=0;x<s.w;x++){
        const size_t k=size_t(y)*s.w+x;
        auto p=evaluate(s,x,y);auto& a=p.surface;
        if(raised){
            const float u=((x+.5f)/s.w-.5f)*s.width;
            const float v=((y+.5f)/s.h-.5f)*s.height;
            const auto object=cast(s,x,y,u,v);
            streak.stain(s,x,y,u,v,object,p.receiving,a);
            auto& layer=object.metal;
            const unsigned code=U(clip(layer.level)*65535.f+.5f);
            face[3*k]=gamma(layer.tint.r);
            face[3*k+1]=gamma(layer.tint.g);
            face[3*k+2]=gamma(layer.tint.b);
            ground[4*k]=Byte(code>>8);
            ground[4*k+1]=quant(layer.rough);
            ground[4*k+2]=Byte(code);
            ground[4*k+3]=255;
            patina[4*k]=quant(layer.metal);
            patina[4*k+1]=quant(s.masks[GroundInk].coverage(x,y));
            patina[4*k+2]=quant(object.loss);
            patina[4*k+3]=255;
            if(patina[4*k+1]>127){
                ++work;
                if(patina[4*k+2]>127)++flaked;
            }
        }
        require(std::isfinite(a.level+a.rough+a.tint.r+a.tint.g+a.tint.b+a.metal+a.opacity),"Nonfinite painted response");
        if(p.bare>.5f)++bare;if(p.wear>.5f)++lost;if(p.ink>.5f)++ink;if(p.stain>.15f)++rust;
        zmin=min(zmin,a.level);zmax=max(zmax,a.level);
        const unsigned h=U(clip(a.level)*65535.f+.5f);
        albedo[k*3]=pixels[k]=gamma(a.tint.r);
        albedo[k*3+1]=pixels[n+k]=gamma(a.tint.g);
        albedo[k*3+2]=pixels[2*n+k]=gamma(a.tint.b);
        relief[k*4]=pixels[3*n+k]=Byte(h>>8);
        relief[k*4+1]=pixels[5*n+k]=quant(a.rough);
        relief[k*4+2]=pixels[4*n+k]=Byte(h);
        relief[k*4+3]=pixels[6*n+k]=quant(a.opacity);
        response[4*k]=quant(a.metal);response[4*k+1]=quant(p.ink);
        response[4*k+2]=quant(p.wear);response[4*k+3]=255;
    }
    require(streak.balanced(),"Weathering ledger");
    s.masks={};
    if(raised){
        require(work>0,"Disappearing metal face");
        png(out/"return.png",s.w,s.h,face,3,true);
        png(out/"engraving.png",s.w,s.h,ground,4,false);
        png(out/"patina.png",s.w,s.h,patina,4,false);
        // The first layer is the actual face of the sign. The second
        // is embossed relief on top of the separate solid lettering.
        Bytes engraving(n*planes),packet;
        for(size_t k=0;k<n;++k){
            engraving[k]=face[3*k];engraving[n+k]=face[3*k+1];engraving[2*n+k]=face[3*k+2];
            engraving[3*n+k]=ground[4*k];engraving[4*n+k]=ground[4*k+2];
            engraving[5*n+k]=ground[4*k+1];engraving[6*n+k]=ground[4*k+3];
        }
        auto chase=info;
        chase.depthCm=.064f;
        require(encode(chase,engraving,packet),"Missing cast finish");
        save(out/"raised.pnt",packet);
        foil(out/"raised.foil",patina,packet,2);
        face.clear();face.shrink_to_fit();
        ground.clear();ground.shrink_to_fit();
        patina.clear();patina.shrink_to_fit();
    }
    require(zmax-zmin>.001f,"Lost relief");
    Bytes packed;
    require(encode(info,pixels,packed),"Sign encode");
    Info check{};Bytes verify;
    require(unpack(packed,info.id,check,verify)&&check==info&&verify==pixels,"Sign readback");
    verify.clear();verify.shrink_to_fit();
    save(out/"sheet.pnt",packed);
    foil(out/"sheet.foil",response,packed,1);
    png(out/"colour.png",s.w,s.h,albedo,3,true);
    png(out/"finish.png",s.w,s.h,relief,4,false);
    png(out/"leaf.png",s.w,s.h,response,4,false);
    auto seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    std::ostringstream receipt;
    receipt<<std::setprecision(10)<<"{\"samples\":"<<n<<",\"checksum\":"<<checksum(pixels.data(),pixels.size())<<",\"metalMaskCRC\":"<<checksum(response.data(),response.size())<<",\"metalArea\":"<<work<<",\"oxidised\":"<<flaked<<",\"wood\":"<<bare<<",\"exposed\":"<<lost<<",\"ink\":"<<ink<<",\"stains\":"<<rust<<",\"releasedIndex\":"<<streak.release<<",\"absorbedIndex\":"<<streak.absorbed<<",\"departedIndex\":"<<streak.escaped<<",\"seamLossIndex\":"<<streak.interrupted<<",\"transverseIndexCm\":"<<streak.sideMoment<<",\"minimum\":"<<zmin<<",\"maximum\":"<<zmax<<",\"seconds\":"<<seconds<<"}";
    return receipt.str();
}
class Letterpress final:public MPxCommand {
public:
    static void* create(){return new Letterpress;}
    MStatus doIt(const MArgList& args)override{
        if(args.length()!=2||!std::getenv("ORRA_JOB_FD"))return MS::kFailure;
        try{
            setResult(MString(paint(args.asString(0).asChar(),args.asString(1).asChar()).c_str()));
            return MS::kSuccess;
        }catch(const std::exception& e){
            MGlobal::displayError(e.what());return MS::kFailure;
        }
    }
};
}
MStatus initializePlugin(MObject o){
    MFnPlugin plugin(o,"Saint Orra","1.0","Any");
    return plugin.registerCommand("orraSign",orra::sign::Letterpress::create);
}
MStatus uninitializePlugin(MObject o){return MFnPlugin(o).deregisterCommand("orraSign");}
