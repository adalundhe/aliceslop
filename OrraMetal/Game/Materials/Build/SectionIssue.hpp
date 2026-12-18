#pragma once
// Compile the registered, ordered occupied sections against the same STK1
// that will be mounted. Inputs are immutable during a cook. An appointment
// describes a possible normal through a construction, never a placement.
#include "Game/Materials/Construction/Sections.hpp"
#include "Engine/Build/OrraDag.hpp"
#include <fstream>
#include <set>
#include <sstream>

namespace game::orra::section_build {
namespace build=::engine::build;
namespace fs=std::filesystem;
using Unit=::engine::fx::Unit;
using Product=::orra::construction::Catalogue;
struct Entry {
    std::string name,approval;
    fs::path path;
};

inline std::string read(const fs::path& file) {
    std::ifstream source(file,std::ios::binary|std::ios::ate);
    source.exceptions(std::ios::badbit|std::ios::failbit);
    auto length=source.tellg();
    if(length<=0)throw std::runtime_error("Empty construction source "+file.string());
    std::string bytes(static_cast<size_t>(length),'\0');
    source.seekg(0);
    source.read(bytes.data(),bytes.size());
    return bytes;
}

inline std::vector<Entry> sources(const fs::path& registry) {
    const auto permit=[](const std::string& name) {
        return !name.empty() && name.find_first_not_of(
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")==std::string::npos;
    };
    std::vector<Entry> rows;
    std::set<std::string> seen;
    std::istringstream file(read(registry));
    std::string line;
    while(std::getline(file,line)){
        if(line.size()<=71 || line.substr(64,2)!="  " || !line.ends_with(".json"))
            throw std::invalid_argument("Invalid line in "+registry.string());
        const auto sha=line.substr(0,64),name=line.substr(66,line.size()-71);
        if(sha.find_first_not_of("0123456789abcdef")!=std::string::npos ||
           !permit(name) || !seen.emplace(name).second)
            throw std::invalid_argument("Bad section chapter "+name);
        const auto path=registry.parent_path()/line.substr(66);
        if(fs::is_symlink(path) || !fs::is_regular_file(path))
            throw std::invalid_argument("Unavailable chapter "+path.string());
        rows.push_back({name,sha,path});
    }
    if(rows.empty()||!file.eof())throw std::runtime_error("Incomplete registry "+registry.string());
    return rows;
}

inline build::DagNodeSpec issue(const fs::path& directory,const fs::path& stock,
                                 const std::string& driver,const std::string& registryName) {
    const fs::path registry=fs::path("Art/Foundry/Construction")/registryName;
    if(registry.filename()!=registryName || registry.extension()!=".sha256" || fs::is_symlink(registry))
        throw std::invalid_argument("Invalid approved section registry");
    const auto entries=sources(registry);
    const auto approved=read(registry);
    const auto target=directory/"Sections.ocn";
    build::DagNodeSpec node;
    node.id="foundry:sections";
    node.kind=build::NodeKind::CookAsset;
    node.deps={"foundry:collection"};
    node.inputFiles={stock,registry};
    for(const auto& e:entries)node.inputFiles.push_back(e.path);
    node.outputFiles={target};
    node.toolFingerprint="construction-ocn1/"+driver+"/"+build::Sha256::hashString(approved).toHex();
    node.inProcessFn=[entries,approved,registry,target,stock](const build::DagExecutionContext&)->build::DagResult<Unit>{
        try {
            if(read(registry)!=approved)throw std::runtime_error("Registry changed during construction");
            const auto raw=read(stock);
            const ::orra::stockroom::Book book({reinterpret_cast<const uint8_t*>(raw.data()),raw.size()});
            std::vector<std::string> json;
            json.reserve(entries.size());
            std::vector<::orra::construction::Plan> plans;
            for(const auto& e:entries){
                json.push_back(read(e.path));
                plans.push_back({e.name,json.back(),e.approval});
            }
            const auto catalogue=Product::compile(book,plans);
            const auto packet=catalogue.encode();
            const auto digest=build::Sha256::hashBytes(packet).toHex();
            if(!(Product::read(book,packet,digest)==catalogue))
                throw std::runtime_error("A material or its layer order was lost");
            return build::detail::atomicWriteBytes(target,packet);
        }catch(const std::exception& e){
            return build::dagErr<Unit>(build::DagStatus::ValidationFailed,target.string(),e.what());
        }
    };
    return node;
}
}
