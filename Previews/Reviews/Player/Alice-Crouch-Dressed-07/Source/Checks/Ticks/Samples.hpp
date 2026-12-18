#pragma once
#include "Projection.hpp"

namespace orra::profileStudy {
// One actual vertex in each XZ cell, retaining the most outboard
// costume site and most inboard item sites. This is a fitting aid.
// Contact measurements use the entire undiscretized triangle pair.
struct Sites {
    struct Datum {
        float x,y,z;
        unsigned face,site;
        unsigned char label,layer,mat,zone;
    };
    static_assert(sizeof(Datum)==24);
    static constexpr unsigned n=1024;
    std::vector<Datum> data=std::vector<Datum>(n*n);
    std::vector<unsigned> cells;
    std::ofstream file;
    void start(const std::filesystem::path& root) {
        file.exceptions(std::ios::badbit|std::ios::failbit);
        file.open(root/"Sites.bin",std::ios::binary);
    }
    void emit(unsigned f,unsigned group,const Pieces& source,const Mesh& mesh,V3 wrist){
        const bool garment=group==8u;
        const float density=garment?2.f:4.f;
        for(size_t i=0;i<source.ids.size();++i){
            const auto& id=source.ids[i];
            const auto& face=source.faces[i];
            if(garment&&(face.hi.y<0.f||face.lo.z>wrist.z+24.f||
                    face.hi.z<wrist.z-64.f||face.lo.x>wrist.x+54.f||face.hi.x<wrist.x-34.f))continue;
            for(unsigned j=0;j<3;++j) {
                const V3 p=face.p[j];
                if(garment&&p.y<=0.f)continue;
                const int x=int(floorf((p.x-wrist.x)*density))+int(n)/2;
                const int z=int(floorf((p.z-wrist.z)*density))+int(n)/2;
                if(unsigned(x)>=n||unsigned(z)>=n)throw std::runtime_error("site too far from wrist");
                const unsigned index=unsigned(z)*n+unsigned(x);
                Datum& sample=data[index];
                if(!sample.face)cells.push_back(index);
                else if(garment?p.y<=sample.y:p.y>=sample.y)continue;
                const auto site=mesh.indices[id.at+j];
                const auto& v=mesh.vertices[site];
                sample={p.x,p.y,p.z,id.at+1u,unsigned(site),uint8_t(id.label),uint8_t(id.layer),uint8_t(v.p.w),uint8_t(v.uv.w)};
            }
        }
        const uint32_t header[]={f,group,uint32_t(cells.size())};
        file.write(reinterpret_cast<const char*>(header),sizeof(header));
        std::vector<Datum> sites;
        sites.reserve(cells.size());
        for(auto k:cells){
            --data[k].face;
            sites.push_back(data[k]);
            data[k].face=0;
        }
        file.write(reinterpret_cast<const char*>(sites.data()),sizeof(Datum)*sites.size());
        cells.clear();
    }
};
} // namespace orra::profileStudy
