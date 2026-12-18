#pragma once
// Only the offline Foundry issuer includes this header. The producer data
// and source registry live under Art. Issued plates remain external inputs.
#include "Thread.hpp"
#include "Engine/Core/Config.hpp"

namespace cloth_authority {
namespace w=::cloth_producer;
namespace core=::engine::core;
using Inputs=std::map<std::string,std::vector<w::Path>>;
using w::require;

inline w::Table policy(const w::Register& ledger){
    const auto path=ledger.desk/"Policy.tsv";
    std::ifstream f(path);
    std::string line;
    require(bool(std::getline(f,line)) &&
            line=="uuid\tproducer\tlayout\tversion\trepresentation\tmaster\tregistration\tguide\treceipt",
            "wrong authority fields");
    w::Table rows;
    while(std::getline(f,line)){
        auto q=w::split(line,'\t');
        require(q.size()==9 && q[1]=="SpindleYRN1" && q[2]=="YRN1" && q[3]=="2027" &&
                (q[4]=="projectedYarn" || q[4]=="opaqueBacked") && rows.emplace(q[0],q).second,
                "duplicate or unusable appointment");
        auto i=ledger.claims.find(q[0]);
        require(i!=ledger.claims.end(),"claimed guide absent");
        const auto& r=i->second;
        require(r[0]=="mounted" && r[5]=="2048" && r[6]==q[5] && r[7]==q[6] &&
                r[9]==q[7] && r[20]==q[8],"revoked, stale or misregistered appointment");
    }
    require(f.eof() && rows.size()==ledger.claims.size(),"unknown marked claim");
    return rows;
}

inline void preflight(const w::Register& ledger,const w::Row& p,const std::string& side,
                      const w::Path& scene,const w::Path& metadata){
    const auto& uid=p.at(0);
    const auto& q=ledger.claims.at(uid);
    require(side==q[5] && w::hashFile(scene)==q[6] && w::hashFile(metadata)==q[14],
            "changed authoring gauge, scene or recipe");
    const auto dir=ledger.folder(q);
    const auto receipt=dir/q[3]/(q[4]+".receipt");
    const auto guide=dir/".weaver"/q[3]/q[4]/"Drawing.yrn";
    w::ensureRegular(scene);
    w::ensureRegular(metadata);
    w::ensureRegular(guide);
    w::ensureRegular(receipt);
    const auto encoded=w::bytes(guide);
    const auto raw=w::bytes(receipt);
    require(w::b::Sha256::hashBytes(encoded).toHex()==q[10] &&
            w::b::Sha256::hashBytes(raw).toHex()==q[20],"changed drawing or issue");
    // V1 is a little endian signed drawing. Read only layout, UUID and
    // representation here. The original producer checks all knots and CRC.
    require(encoded.size()>88 && std::string(encoded.begin(),encoded.begin()+4)==p[2] &&
            encoded[25]==0 && encoded[26]==0 && encoded[27]==0 &&
            ((encoded[24]&1u)!=0)==(p[4]=="projectedYarn"),"wrong mask representation");
    auto digits=w::plain(uid);
    for(size_t j=0;j<16;++j)
        require(encoded[4+j]==std::stoul(digits.substr(2*j,2),nullptr,16),"drawing points to a different master");
    const auto file=receipt.string();
    auto obj=core::requireConfigOrThrow(core::parseConfigJson(
        {reinterpret_cast<const char*>(raw.data()),raw.size()},file));
    require(obj.isObject(),"not a drawing receipt");
    core::ConfigReader r(obj.asObject(),file);
    require(r.requireString("maya")==p[3] && r.requireString("mtoa")==q[16] &&
            r.requireString("uuid")==uid && r.requireString("sourceScene")==p[5] &&
            r.requireString("registration")==p[6] && r.requireString("scene")==p[7] &&
            r.requireString("drawing")==q[10] && r.requireString("sampler")==q[11] &&
            r.requireString("digest")==q[8] && r.requireBool("complete") && r.requireBool("rejections") &&
            !r.requireBool("externalDrawing") && r.ok(),"wrong version, source, aperture or authoring proof");
}

inline std::vector<bool> dispatch(w::Dag& dag,const w::Path& base,const w::Path& python,
                                  const std::string& driver,const Inputs& inputs) {
    const w::Register ledger(dag);
    const auto approvals=policy(ledger);
    const auto& selected=inputs.at("stock");
    const auto gauge=inputs.at("side").at(0).string();
    require(inputs.at("side").size()==1&&inputs.at("chart").size()==selected.size()&&
            inputs.at("scene").size()==selected.size()&&inputs.at("metadata").size()==selected.size(),
            "unequal source selection");
    std::vector<bool> claimed(selected.size(),false);
    std::set<std::string> selectedIds;
    // Classify the entire request before adding any nodes. Only exact
    // physical identities select a producer. Labels are negative controls.
    for(size_t i=0;i<selected.size();++i){
        const auto id=selected[i].string();
        const auto label=inputs.at("chart").at(i).string();
        require(selectedIds.insert(id).second,"repeated target UUID");
        const auto row=ledger.stocks.find(id);
        if(row==ledger.stocks.end()){
            for(const auto& [other,fields]:ledger.stocks){
                (void)other;
                require(fields[0]+":"+fields[1]!=label,"unknown UUID over a registered label");
            }
            continue;
        }
        const auto& rec=row->second;
        require(rec[2]=="stock" && rec[0]+":"+rec[1]==label,"misbound or service-state drawing");
        const auto accepted=approvals.find(id);
        if(accepted==approvals.end()){
            require(!ledger.claims.contains(id),"unmatched marked drawing");
            continue;
        }
        const auto scene=ledger.root/inputs.at("scene").at(i);
        const auto metadata=ledger.root/inputs.at("metadata").at(i);
        const auto article=ledger.root/"Art/Foundry/Weaving"/rec[0];
        require(scene==w::Path(article.string()+".ma")&&metadata==w::Path(article.string()+".json"),
                "unregistered master location");
        preflight(ledger,accepted->second,gauge,scene,metadata);
        claimed[i]=true;
    }
    for(size_t i=0;i<selected.size();++i)if(claimed[i]){
        auto id=selected[i].string();
        const auto& q=ledger.claims.at(id);
        require(w::mountIfClaimed(dag,base,python,driver,q[3],q[4],id,gauge,"chart:"+id+":"+gauge,ledger),
                "marked producer not installed");
    }
    return claimed;
}
} // namespace cloth_authority
