#pragma once
#include "Engine/Build/OrraDag.hpp"
#include "Game/Environment/StockBook.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <utility>

// This header contributes nodes to the caller's graph. It never runs a tool.
namespace cloth_producer {
namespace fs=std::filesystem;
namespace b=engine::build;
using Path=fs::path;
using Dag=b::OrraDagEngine;
using Spec=b::DagNodeSpec;
using Unit=engine::fx::Unit;
using Files=std::vector<Path>;
using Raw=std::vector<uint8_t>;
using Row=std::vector<std::string>;
using Table=std::map<std::string,Row>;
inline void require(bool ok,const std::string& message) {
    if(!ok) throw std::runtime_error("Spindle "+message);
}
inline std::string hashFile(const Path& p) {
    auto digest=b::Sha256::hashFile(p);
    if(!digest)throw std::runtime_error(digest.error().format());
    return digest.value().toHex();
}
inline Raw bytes(const Path& p) {
    std::ifstream f(p,std::ios::binary|std::ios::ate);
    f.exceptions(std::ios::badbit|std::ios::failbit);
    const std::streamoff n=f.tellg();
    require(n>0,"empty "+p.string());
    Raw data(static_cast<size_t>(n));
    f.seekg(0);
    f.read(reinterpret_cast<char*>(data.data()),n);
    return data;
}
inline void put(Dag& dag,Spec spec) {
    spec.requiresGpuOrCompileLock=true;
    auto status=dag.addNode(std::move(spec));
    if(!status)throw std::runtime_error(status.error().format());
}
inline void dedupe(Files& items) {
    std::sort(items.begin(),items.end());
    items.erase(std::unique(items.begin(),items.end()),items.end());
}
inline Row split(const std::string& line,char delimiter) {
    Row row;
    std::istringstream f(line);
    std::string field;
    while(std::getline(f,field,delimiter)) row.push_back(field);
    return row;
}
inline bool slug(const std::string& s) {
    return !s.empty() && s.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_0123456789")==std::string::npos;
}
inline bool hex(const std::string& s,size_t n) {
    return s.size()==n && s.find_first_not_of("0123456789abcdef")==std::string::npos;
}
inline std::string plain(const std::string& uuid) {
    require(uuid.size()==36&&uuid[8]=='-'&&uuid[13]=='-'&&uuid[18]=='-'&&uuid[23]=='-',"UUID layout");
    std::string compact;
    for(char c:uuid)if(c!='-')compact.push_back(c);
    require(hex(compact,32)&&compact!=std::string(32,'0'),"UUID digits");
    return compact;
}
// All source and custody paths are relative to the actual DAG root.
// Only selected appointments require local media under Saved.
inline constexpr const char* sourceSeal="4415b9090a6148ce5b62d2be2ec8f3eba1988c2a89c3840e33824d942ff8cb72";
inline void ensureRegular(const Path& p) {
    require(fs::is_regular_file(p) && fs::canonical(p)==p,"indirect or missing input "+p.string());
}
struct Register {
    Path root,desk,w,list,charts,headers;
    std::string pin;
    Table stocks,claims;
    explicit Register(const Dag& dag) :
        root(dag.repoRoot()),desk(root/"Art/Foundry/Weaving/Issued"),w(root/"Saved/Foundry/Weaving"),
        list(desk/"Mounted.tsv"),charts(root/"Art/Foundry/Weaving/HighResolution/Register.csv"),
        headers(root/"OrraMetal/Game/Materials/Build") {
        require(fs::canonical(root)==root,"noncanonical project");
        const auto registry=desk/"Registry.sha256";
        ensureRegular(registry);
        require(hashFile(registry)==sourceSeal,"changed source manifest");
        std::ifstream custody(registry);
        std::set<std::string> required{"Assemble.py","Mounted.tsv","Policy.tsv"};
        std::string record;
        while(std::getline(custody,record)) {
            require(record.size()>66 && record.substr(64,2)=="  " && hex(record.substr(0,64),64),
                    "invalid source manifest");
            const std::string name=record.substr(66);
            require(required.erase(name)==1,"foreign source entry");
            ensureRegular(desk/name);
            require(hashFile(desk/name)==record.substr(0,64),"changed authorization "+name);
            if(name=="Mounted.tsv")pin=record.substr(0,64);
        }
        require(custody.eof()&&required.empty(),"missing source appointment");
        ensureRegular(charts);
        require(hashFile(charts)=="b379648fbc05b3f40d45f435626d81b1e10228089f5abe5859863bfff3bcc6e4",
                "changed physical chart register");
        std::ifstream ground(charts),file(list);
        std::string line;
        require(bool(std::getline(ground,line))&&line.starts_with("book,key,condition,uuid,"),"ground schema");
        while(std::getline(ground,line)) {
            auto r=split(line,',');
            require(r.size()>=4&&stocks.emplace(r[3],r).second,"conflicting stock or service ID");
        }
        require(ground.eof()&&!stocks.empty(),"unreadable ground register");
        require(bool(std::getline(file,line))&&line=="state\tuuid\tarchive\tbook\tkey\tside\tmaster\tregistration\tprint\tscene\tdrawing\tsampler\tcoverage\topaque\tmetadata\trecipe\tmtoa\tlayout\tbuild\tbinary\treceipt\tsource\tguides","claims schema");
        std::set<std::string> taken;
        while(std::getline(file,line)) {
            auto r=split(line,'\t');
            require(r.size()==23 && (r[0]=="mounted"||r[0]=="revoked"),"claim fields");
            const auto& key=r[1];
            (void)plain(key);
            const auto it=stocks.find(key);
            require(it!=stocks.end() && it->second[2]=="stock" && it->second[0]==r[3] && it->second[1]==r[4] &&
                    slug(r[3])&&slug(r[4])&&(r[5]=="2048"||r[5]=="4096"),"misplaced stock "+key);
            require(claims.emplace(key,r).second,"duplicate physical claim "+key);
            const Path rel=r[2];
            require(slug(r[2])&&rel.filename()==rel,
                    "outside producer");
            for(auto n:{6,7,8,9,10,11,14,15,17,18,19,20,21,22})
                require(hex(r[n],64),"digest "+key);
            for(auto n:{8,10,20})require(taken.insert(r[n]).second,"reused plate, curve or receipt");
        }
        require(file.eof()&&!claims.empty(),"unreadable producer register");
    }
    Files common() const {
        Files inputs{headers/"Thread.hpp",headers/"WarpTickets.hpp",desk/"Assemble.py",
                     desk/"Registry.sha256",desk/"Policy.tsv",list,charts};
        const auto art=root/"Art/Foundry";
        const auto stock=art/"Weaving";
        const auto hi=stock/"HighResolution";
        for(const char* file:{"controls.py","Witness.py","check.py","probe.py","articles.py",
                               "drawing.py","wire.py","spindle.py","weaver.py","Service.hpp","Measure.hpp",
                               "Spindle.hpp","Scene.hpp","Weaver.cpp","build.sh"})
            inputs.push_back(hi/file);
        for(const char* file:{"Press/Encode.hpp","Press/index.py","Press/package.py","Courses/courses.py","Weaving/loom.py"})
            inputs.push_back(art/file);
        inputs.push_back(root/"OrraMetal/Game/Environment/Print.hpp");
        return inputs;
    }
    Path folder(const Row& r)const{return w/r[2]/("stock"+r[5]);}
    void declare(Files& files,const Row& r)const {
        const auto source=root/"Art/Foundry/Weaving"/r[3];
        for(const char* suffix:{".ma",".loom",".json",".orra"})files.emplace_back(source.string()+suffix);
        const auto bin=w/r[2]/"bin";
        for(const char* name:{"Binary.sha256","Build.sha256","orraWeave.bundle"})files.push_back(bin/name);
        const auto set=folder(r);
        const auto guide=set/".weaver"/r[3]/r[4];
        for(const char* name:{"Source.json","Drawing.json","Drawing.yrn","Drawing.ma"})files.push_back(guide/name);
        for(const char* name:{"Rows.wsp","Drawing.writing.ma","plate.pnt"})
            require(!fs::exists(guide/name)&&!fs::is_symlink(guide/name),"uncompleted print "+r[1]);
        files.push_back(set/r[3]/(r[4]+".receipt"));
        files.push_back(set/r[3]/(r[4]+".pnt"));
    }
};

inline void reference(const Raw& payload,const ::orra::stockroom::Record& record,const Row& q){
    namespace p=::orra::print;
    require(b::Sha256::hashBytes(payload).toHex()==q[8],"plate SHA");
    const auto id=plain(q[1]);
    for(size_t i=0;i<16;++i){
        require(record.id.bytes[i]==std::stoul(id.substr(2*i,2),nullptr,16),"STK identity");
    }
    for(size_t i=0;i<32;++i) {
        require(record.scene[i]==std::stoul(q[6].substr(2*i,2),nullptr,16)&&
                record.registration[i]==std::stoul(q[7].substr(2*i,2),nullptr,16),"STK provenance");
    }
    p::Info info{};
    p::Bytes decoded;
    const size_t side=std::stoul(q[5]), count=side*side;
    require(p::unpack(payload,record.id.bytes,info,decoded)&&record.accepts(info)&&
            record.chart.section==::orra::stockroom::Section::SurfaceHeight&&info.width==side&&
            info.height==side&&decoded.size()==count*7,"PNT2 dimensions and physical domain");
    const ::orra::stockroom::Master visible(record,payload);
    uint64_t integrated=0,opaque=0,empty=0;
    uint32_t minimum=65536,maximum=0;
    for(size_t i=0;i<count;++i) {
        const auto alpha=decoded[6*count+i];
        if(visible.colour[4*i+3]!=alpha||visible.colour[4*i]!=decoded[i]||
           visible.colour[4*i+1]!=decoded[count+i]||visible.colour[4*i+2]!=decoded[2*count+i]||
           visible.detail[4*i]!=decoded[4*count+i]||visible.detail[4*i+1]!=decoded[3*count+i]||
           visible.detail[4*i+2]!=decoded[5*count+i]||visible.detail[4*i+3]!=decoded[5*count+i])
            throw std::runtime_error("Stock reader changed a linear or sRGB source lane");
        integrated+=alpha;
        opaque+=(alpha>127);
        empty+=(alpha==0);
        if(alpha) {
            const auto height=(uint32_t(decoded[3*count+i])<<8)|uint32_t(decoded[4*count+i]);
            minimum=std::min(minimum,height);
            maximum=std::max(maximum,height);
        }
    }
    const double fraction=double(integrated)/(255.*double(count));
    require(opaque==std::stoull(q[13])&&std::abs(fraction-std::stod(q[12]))<=6.e-10&&
            maximum>minimum&&opaque>0&&
            (opaque==count ? integrated==255ull*count && empty==0 : empty>0),
            "opening or section mismatch");
}

// This predicate claims a physical UUID in an existing registry. Unknown IDs outside
// the seven books are returned to the caller, never selected by label or filename.
// A registered textile without a signed issue is an error in this production graph.
inline bool mountIfClaimed(Dag& dag,const Path& base,const Path& python,const std::string& driver,
      const std::string& book,const std::string& key,const std::string& uuid,const std::string& side,
      const std::string& verify,const Register& ledger) {
    require(ledger.root==dag.repoRoot(),"mixed build roots");
    (void)plain(uuid);
    if(!ledger.stocks.contains(uuid)) {
        for(const auto& entry:ledger.stocks)
            require(entry.second[0]!=book||entry.second[1]!=key,"unknown ID for registered address");
        return false;
    }
    const auto found=ledger.claims.find(uuid);
    require(found!=ledger.claims.end(),"no issued textile "+uuid);
    const Row q=found->second;
    require(q[0]=="mounted"&&q[3]==book&&q[4]==key&&q[5]==side,"revoked or mismatched issue "+uuid);
    const auto out=(ledger.root/base).lexically_normal();
    const auto rel=out.lexically_relative(ledger.root);
    const auto apart=out.lexically_relative(ledger.w);
    require(!rel.empty()&&rel!="."&&*rel.begin()!=".."&&out!=ledger.w&&
            !apart.empty()&&*apart.begin()=="..","invalid issue destination");
    const auto folder=out/"Prints"/side/book;
    const auto packet=folder/(key+".pnt");
    const auto stamp=folder/(key+".stamp");
    const auto receipt=folder/(key+".receipt");
    const auto layout=out/"Spindle"/side/uuid/"Layout.stk";
    const auto finalLayout=out/"Stock"/side/uuid/"Registration.stk";
    const auto tool=(ledger.root/python).lexically_normal();
    const auto assembler=ledger.desk/"Assemble.py";
    const auto issueID="spindle:"+uuid+":"+side;
    const auto tag="SpindleYRN1/"+driver+"/"+ledger.pin+"/"+sourceSeal;
    Spec make;
    make.id=issueID;
    make.kind=b::NodeKind::CookAsset;
    make.workingDir=ledger.root;
    make.deps={"foundry:collection"};
    make.inputFiles=ledger.common();
    ledger.declare(make.inputFiles,q);
    make.inputFiles.push_back(tool);
    for(const auto& file:make.inputFiles)
        if(file!=tool)ensureRegular(file);
    make.inputFiles.push_back(out/"Collection.json");
    make.inputFiles.push_back(out/"Collection.stk");
    dedupe(make.inputFiles);
    make.outputFiles={packet,stamp,receipt,layout};
    make.toolFingerprint=tag+"/"+hashFile(tool);
    make.argv={tool.string(),"-IB",assembler.string(),ledger.w.string(),out.string(),ledger.list.string(),
               ledger.pin,uuid,side,book,key};
    put(dag,std::move(make));

    Spec verifyNode;
    verifyNode.id=verify;
    verifyNode.kind=b::NodeKind::ValidateAsset;
    verifyNode.workingDir=ledger.root;
    verifyNode.deps={issueID};
    verifyNode.inputFiles={packet,stamp,receipt,layout,ledger.list,ledger.desk/"Policy.tsv",
                           ledger.desk/"Registry.sha256",ledger.headers/"Thread.hpp",ledger.headers/"WarpTickets.hpp",
                           ledger.root/"OrraMetal/Game/Environment/Print.hpp",
                           ledger.root/"OrraMetal/Game/Environment/StockBook.hpp",
                           ledger.root/"OrraMetal/Game/Environment/StockChart.h"};
    verifyNode.outputFiles={finalLayout};
    verifyNode.toolFingerprint=tag+"/decode";
    verifyNode.inProcessFn=[=](const b::DagExecutionContext&)->b::DagResult<Unit>{
        try{
            require(hashFile(receipt)==q[20],"altered original receipt");
            const Raw stock=bytes(layout);
            const ::orra::stockroom::Book table(stock);
            require(table.all().size()==1,"not one chart");
            reference(bytes(packet),table.all().front(),q);
            return b::detail::atomicWriteBytes(finalLayout,stock);
        } catch(const std::exception& e) {
            return b::dagErr<Unit>(b::DagStatus::ValidationFailed,finalLayout.string(),e.what());
        }
    };
    put(dag,std::move(verifyNode));
    return true;
}

} // namespace cloth_producer
