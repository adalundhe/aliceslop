#pragma once
#include "Game/Characters/Nell/Ornament.hpp"
#include "Game/Runtime/Shared.h"
#include "Game/Characters/Garments/LayerContact.hpp"
#include "Samples.hpp"
#include <fstream>
#include <iomanip>

namespace orra::profileStudy {
struct Outline {
    // Use the same authored ornament mesh and post-pose compute pass as the
    // scene. Only measure the positions on the CPU. No camera is generated.
    SurfaceProbe gpu{[](const Mesh& base) {
        tailoring::Ornament fitting(base);
        Mesh shell;
        shell.vertices=base.vertices;
        fitting.install(shell);
        return std::move(fitting.mounts);
    }};
    enum Tool { Flesh, Glove, Nail, Mount, Pommel, Grip, Guard, Blade, Count };
    static constexpr const char* names[Count]={"skin","glove","nail","mount","pommel","grip","guard","blade"};
    std::array<Pieces, Count> tools;
    Pieces panels;
    std::array<bool,1680> requested{};
    std::ofstream out;
    Sites sites;

    explicit Outline(const std::filesystem::path& root) {
        selftest();
        sites.start(root);
        std::ifstream list(root/"Frames.txt");
        unsigned n=0;
        while(list>>n){
            if(requested.at(n))throw std::runtime_error("duplicate frame");
            requested[n]=true;
        }
        if(!list.eof()||!requested[0]||!requested[1679])throw std::runtime_error("Missing control frames");
        out.exceptions(std::ios::badbit|std::ios::failbit);
        out.open(root/"Clearance.csv");
        out<<std::setprecision(10);
        out<<"frame,feature,cuts,outCm,under,over,toolFace,panelFace,zone,material,cut,layer,toolX,toolY,toolZ,panelX,panelY,panelZ,bindX,bindY,bindZ,toolBindX,toolBindY,toolBindZ\n";
        const auto& mesh=gpu.hero.mesh;
        const auto& dress=*gpu.hero.dress;
        std::vector<unsigned> guide(dress.panel.guide.size(),DressStudy::Cuts);
        std::vector<uint8_t> label(mesh.vertices.size(),DressStudy::Cuts),pinned(mesh.vertices.size());
        for(unsigned c=0;c<DressStudy::Cuts;++c){
            const auto& piece=dress.cut[c];
            for(unsigned i=0;i<piece.rows*piece.columns;++i)guide.at(piece.base+i)=c;
        }
        for(const auto& pin:dress.pins){
            label.at(pin.site)=guide.at(pin.tap(0));
            pinned.at(pin.site)=weave::LayerSite::from(pin).reachCm(dress.panel.guide)>0.f?2:1;
        }
        for(unsigned k=0;k<mesh.indices.size();k+=3){
            const auto* j=mesh.indices.data()+k;
            const auto& v=mesh.vertices[j[0]];
            const auto uv=v.uv;
            const auto mat=unsigned(v.p.w);
            if(uv.w==7.f||uv.w==3.f||uv.w==5.f||uv.w==6.f){
                unsigned layer=mat==6?3u:mat==7||mat==8?1u:0u;
                unsigned a=pinned[j[0]],b=pinned[j[1]],c=pinned[j[2]];
                if(a||b||c)layer=a==2&&b==2&&c==2?5:a==1&&b==1&&c==1?7:6;
                if(uv.z==-5.f&&mat==7)layer=10;
                else if((mat==7||mat==8)&&v.c.w<0.f){
                    const auto slot=unsigned(-1.f-v.c.w);
                    layer=slot>=56&&slot<135?9:8;
                }
                const unsigned part=label[j[1]]==label[j[2]]?label[j[1]]:label[j[0]];
                panels.ids.push_back({k,part,layer});
            }else if(uv.w==8.f){
                // Bands describe the triangle by its centroid along the
                // authored hilt. The overall rigid result covers every face.
                const V3 centre=(v.p.xyz+mesh.vertices[j[1]].p.xyz+mesh.vertices[j[2]].p.xyz)/3.f;
                const float span=(centre.x-10.715f)*.985f-(centre.z-79.968f)*.173f;
                const Tool feature=span< -7.4f?Pommel:span<5.3f?Grip:span<9.45f?Guard:Blade;
                tools[feature].ids.push_back({k,mat,1});
            }else if(uv.w==2.f&&mountChart(uv)){
                tools[Mount].ids.push_back({k,mat,1});
            }else if(uv.w==2.f&&gloveChart(uv)){
                const auto feature=mat==5?Flesh:mat==9?Nail:Glove;
                tools[feature].ids.push_back({k,mat,11});
            }
        }
        panels.prepare(mesh);
        std::printf("Panels %zu\n",panels.ids.size());
        for(unsigned i=0;i<Count;++i){
            tools[i].prepare(mesh);
            std::printf("%s %zu\n",names[i],tools[i].ids.size());
        }
    }
    void sample(Rig& rig,const City&,unsigned f){
        rig.pose(float(rig.listeningSample())/120.f);
        gpu.update(rig,rig.listeningSample(),f==0);
        if(!requested.at(f))return;
        const auto* live=gpu.read();
        const auto& mesh=gpu.hero.mesh;
        panels.fit(mesh,live);
        const V3 wrist=simd_mul(rig.bones[8],simd_make_float4(resources::SkeletonBind::Nell.data.rightWristCm,1.f)).xyz;
        sites.emit(f,8,panels,mesh,wrist);
        auto v3=[&](V3 p){out<<','<<p.x<<','<<p.y<<','<<p.z;};
        auto bound=[&](const FaceId& id)->V3{
            const auto* p=mesh.indices.data()+id.at;
            const auto& v=mesh.vertices;
            return (v[p[0]].p.xyz+v[p[1]].p.xyz+v[p[2]].p.xyz)/3.f;
        };
        for(unsigned i=0;i<Count;++i){
            tools[i].fit(mesh,live);
            sites.emit(f,i,tools[i],mesh,wrist);
            Gap gap;
            Sweep sweep{tools[i],panels,gap};
            sweep.check();
            if(gap.out> -1.e6)sweep.check<true>();
            if(gap.over)throw std::runtime_error("Strict crossing beyond claimed clearance");
            out<<f<<','<<names[i]<<','<<gap.cuts;
            if(gap.out< -1.e6){
                if(gap.cuts)throw std::runtime_error("Intersection without a projection");
                out<<",,,,,,,,,,,,,,,,,,,,,,\n";
                continue;
            }
            const auto& v=mesh.vertices[mesh.indices[gap.occupied.at]];
            out<<','<<gap.out<<','<<gap.under<<','<<gap.over<<','<<gap.moving.at<<','<<gap.occupied.at
               <<','<<unsigned(v.uv.w)<<','<<unsigned(v.p.w)<<','<<gap.occupied.label<<','<<gap.occupied.layer;
            for(Corner p:{gap.from,gap.to})out<<','<<p.x<<','<<p.y<<','<<p.z;
            v3(bound(gap.occupied));v3(bound(gap.moving));
            out<<'\n';
        }
        out.flush();
    }
    void finish(){out.close();sites.file.close();}
};
} // namespace orra::profileStudy
