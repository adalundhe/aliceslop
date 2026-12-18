#pragma once
#include "Engine/Cooker/NativeGpuAssetCooker.hpp"
#include "Game/Environment/StockBook.hpp"
#include <charconv>

// Issued masters keep their UUID across texture residency changes. Colour
// and measured section have independent asset UUIDs in the same ORCK file.
namespace orra::stockroom::paired {
namespace ck = ::engine::cooker;
struct Keys {
    Uuid owner, bundle;
    std::array<Uuid,2> images;
    Uuid seal{};
};
inline void checkCook(bool ok,const char* why){
    if(!ok) throw std::runtime_error(why);
}
inline void validateKeys(const Keys& keys){
    std::array<Uuid,4> ids{keys.owner,keys.bundle,keys.images[0],keys.images[1]};
    if(keys.seal)checkCook(std::find(ids.begin(),ids.end(),keys.seal)==ids.end(),"A barrier is not a pigment channel");
    std::sort(ids.begin(),ids.end());
    checkCook(ids[0] && std::adjacent_find(ids.begin(),ids.end())==ids.end(),"Ambiguous chart ID");
}

template<size_t N> std::array<uint8_t,N> parseTag(std::string_view value) {
    std::array<uint8_t,N> bytes{};
    checkCook(value.size()==2*N,"Incomplete surface identity");
    for (size_t i=0;i<N;++i){
        const char* first=value.data()+2*i;
        auto parsed=std::from_chars(first,first+2,bytes[i],16);
        checkCook(parsed.ec==std::errc{} && parsed.ptr==first+2,"Invalid surface identity");
    }
    return bytes;
}

inline constexpr std::array formats{ck::CookTextureFormat::Rgba8Srgb, ck::CookTextureFormat::Rgba8Unorm};
// The two images in a plate have different colour transfer and their own IDs.
// Native stream bundles carry a single codec. Chunk zero binds image roles to
// the physical owner. Individual chunks afterwards are addressed by file offset.
struct Directory {
    Uuid owner{};
    std::array<ck::CookTextureDesc,2> channels{};
    // Independent scalar UNORM16-LE plan fraction. Never a reflected colour component.
    // Zero UUID means the stock supplied no spatial barrier measurement.
    Uuid seal{};
};
static_assert(sizeof(Directory)==128 && std::has_unique_object_representations_v<Directory>);

inline Directory describe(const Keys& keys, uint32_t side) {
    validateKeys(keys);
    checkCook(std::has_single_bit(side) && uint64_t(side)*side<=UINT32_MAX/4,"Invalid physical texture side");
    const auto count=uint32_t(std::bit_width(side));
    Directory d{keys.owner,{},keys.seal};
    for(unsigned c=0;c<2;++c)
        d.channels[c]={keys.images[c],side,side,count,1u+c*count,
                       uint32_t(formats[c]),uint32_t(ck::CookMipFilter::Box),0,0};
    return d;
}
struct Slice {
    uint64_t fileOffset;
    uint32_t width, height, rowPitchBytes, byteSize;
};

class PairedChart {
    std::span<const uint8_t> bytes;
    std::array<std::vector<Slice>,2> slices;
    std::vector<Slice> barriers;
    Directory table{};
    Uuid archive{};
public:
    PairedChart(std::span<const uint8_t> source,const Keys& keys,uint32_t side,
                const ck::NativeGpuAssetCookerConfig& cfg)
        :bytes(source),table(describe(keys,side)),archive(keys.bundle){
        // MTLIO raw offsets are incompatible with concatenated LZFSE blocks.
        // The OrraPak can still compress at the release boundary.
        checkCook(cfg.enabled && cfg.verifyChecksumOnUnpack,"Require verified native chunks");
        auto opened=ck::OrckV2StreamBundleView::open(bytes,cfg);
        if(!opened)throw std::runtime_error(ck::nativeCookErrorName(opened.error()));
        const auto& view=opened.value();
        const auto& h=view.header();
        const auto levels=table.channels[0].mipCount;
        const auto endOfDirectory=h.chunkTableOffset+uint64_t(h.chunkCount)*sizeof(ck::CookedStreamChunkHeader);
        checkCook(h.flags==ck::kOrraCookFlagLittleEndianArm64 &&
            !memcmp(h.bundleUuid,archive.bytes.data(),archive.bytes.size()) &&
            h.chunkCount==1u+(keys.seal?3u:2u)*levels && h.chunkTableOffset>=sizeof(h) &&
            h.payloadOffset>=endOfDirectory && h.payloadOffset<=bytes.size() &&
            !h.v1CompatOffset && !h.v1CompatBytes && !h.meshletV2Count &&
            !h.quantizedVertexCount && !h.dagNodeCount && !h.reserved &&
            h.textureCodec==ck::kCodecRgba8Unorm && h.chunkCompressionCodec==ck::kChunkUncompressed,
            "Wrong paired chart contents");
        // The native writer aligns every section, including the end of
        // the bundle. Accept only its exact, zero-filled gaps. A raw
        // byte span ending after the last texel is usually truncated.
        const uint64_t alignment=std::max<uint64_t>(cfg.sectionAlignmentBytes,16u);
        auto aligned=[&](uint64_t from,uint64_t to){
            if(to<from||to>bytes.size()||to-from>=alignment||to%alignment!=0)return false;
            return std::all_of(bytes.data()+from,bytes.data()+to,[](uint8_t x){return !x;});
        };
        checkCook(aligned(sizeof(h),h.chunkTableOffset)&&aligned(endOfDirectory,h.payloadOffset),
                  "Noncanonical directory alignment");
        auto cursor=h.payloadOffset;
        auto entry=[&](uint32_t i,uint32_t len,unsigned flags,unsigned level){
            const auto record=view.chunkHeader(i);
            checkCook(aligned(cursor,record.fileOffset) &&
                      record.codec==ck::kChunkUncompressed &&
                      record.flags==(flags|ck::kChunkFlagMtlIoReady) &&
                      record.mipOrLodLevel==level && record.uncompressedBytes==len &&
                      record.compressedBytes==len,"Invalid or overlapping material slice");
            cursor=record.fileOffset+len; // view already validates end against its mapped lease
            return record.fileOffset;
        };
        const auto index=entry(0,sizeof(Directory),ck::kChunkFlagNone,0);
        checkCook(!memcmp(source.data()+index,&table,sizeof(table)),"Wrong stock, texture UUID or encoding");
        for(unsigned c=0;c<2;++c){
            for(uint32_t j=0;j<levels;++j){
                const uint32_t width=side>>j;
                const uint32_t n=width*width*4u;
                const auto pos=entry(table.channels[c].firstMip+j,n,ck::kChunkFlagTextureMip,j);
                slices[c].push_back({pos,width,width,4u*width,n});
            }
        }

        if(keys.seal)for(uint32_t j=0;j<levels;++j) {
            const uint32_t width=side>>j;
            const uint32_t n=width*width*2u;
            const auto pos=entry(1u+2u*levels+j,n,ck::kChunkFlagNone,j);
            barriers.push_back({pos,width,width,2u*width,n});
        }
        checkCook(aligned(cursor,bytes.size()),"Trailing or misaligned material data");
    }
    const auto& barrierLevels()const{return barriers;}
    const auto& textures()const{return table.channels;}
    const auto& mipsOf(unsigned channel)const{return slices.at(channel);}
    Uuid bundle()const{return archive;}
    Uuid material()const{return table.owner;}
    std::span<const uint8_t> mipPixels(const Slice& mip)const{
        checkCook(mip.fileOffset<=bytes.size() && mip.byteSize<=bytes.size()-mip.fileOffset,
                  "Invalid physical texture extent");
        return bytes.subspan(mip.fileOffset,mip.byteSize);
    }
};

// No transcoding. The cooker verifies the decoded content of every CRC/SHA
// chunk against its admitted Maya level. The runtime authenticates the mapped
// file once against the installed release hash before publishing either plane.
using Layers = std::vector<std::array<::orra::print::Bytes,2>>;
using Barriers=std::vector<::orra::print::Bytes>;
inline ::orra::print::Bytes issue(const Keys& keys, uint32_t side, const Layers& levels,
                        const ck::NativeGpuAssetCookerConfig& cfg, const Barriers& access) {
    const Directory index=describe(keys,side);
    checkCook(cfg.enabled && cfg.verifyChecksumOnUnpack,"Native cooker and verification required");
    checkCook(access.size()==(keys.seal?levels.size():0u),"Missing or unowned seal field");
    checkCook(levels.size()==index.channels[0].mipCount,"Insufficient physical levels");
    std::vector<ck::StreamChunkInput> chunks;
    chunks.push_back({{reinterpret_cast<const uint8_t*>(&index),sizeof(index)},0,ck::kChunkFlagNone});
    for(unsigned c=0;c<2;++c){
        unsigned width=side;
        for(unsigned m=0;m<levels.size();++m){
            checkCook(levels[m][c].size()==4ull*width*width,"Truncated constituent section");
            chunks.push_back({levels[m][c],uint16_t(m),ck::kChunkFlagTextureMip});
            width>>=1;
        }
    }
    for(unsigned m=0;m<access.size();++m) {
        const auto n=side>>m;
        checkCook(access[m].size()==2ull*n*n,"Truncated barrier channel");
        chunks.push_back({access[m],uint16_t(m),ck::kChunkFlagNone});
    }
    // Ask the engine for raw, directly addressable mip spans for this stream.
    // The registry's default compression for other resources remains untouched.
    auto result=ck::packOrckV2StreamBundle(keys.bundle,chunks,cfg,ck::kChunkUncompressed,ck::kCodecRgba8Unorm);
    if(!result)throw std::runtime_error(ck::nativeCookErrorName(result.error()));
    auto bytes=std::move(result.value());
    const PairedChart image(bytes,keys,side,cfg);
    const auto view=ck::OrckV2StreamBundleView::open(bytes,cfg);
    checkCook(bool(view),"Unreadable native stream");
    for(unsigned i=0;i<chunks.size();++i){
        auto restored=view.value().unpackChunk(i,cfg);
        if(!restored)throw std::runtime_error(ck::nativeCookErrorName(restored.error()));
        const auto& raw=restored.value();
        const auto& claim=chunks[i].payload;
        checkCook(raw.size()==claim.size() && !memcmp(raw.data(),claim.data(),raw.size()),
                  "Changed Maya sample during cooking");
        if(i>0){
            const auto c=(i-1)/levels.size(),m=(i-1)%levels.size();
            const auto mapped=image.mipPixels(c==2?image.barrierLevels().at(m):image.mipsOf(unsigned(c)).at(m));
            checkCook(mapped.size()==claim.size() && !memcmp(mapped.data(),claim.data(),mapped.size()),
                      "Incorrect direct stream offset");
        }
    }
    return bytes;
}
} // namespace orra::stockroom::paired
