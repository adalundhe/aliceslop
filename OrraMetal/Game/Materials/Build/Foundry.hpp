#pragma once
#include <mach-o/dyld.h>
#include <sstream>
#import <Metal/Metal.h>
#include "Engine/Build/OrraDag.hpp"
#include "Game/Environment/StockBook.hpp"
#include "Game/Runtime/ProjectConfig.hpp"
#include "Plates.hpp"
#include "WarpTickets.hpp"
#include <map>
#include "SectionIssue.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace game::orra::foundry {
namespace fs = std::filesystem;
namespace build = engine::build;
using File = fs::path;
using Bytes = std::vector<uint8_t>;
using Spec = build::DagNodeSpec;
using Unit = ::engine::fx::Unit;

inline void require(bool ok, const std::string& why) {
    if (!ok) throw std::runtime_error(why);
}
template<class T> T unwrap(build::DagResult<T> result) {
    if (!result) throw std::runtime_error(result.error().format());
    return std::move(result).value();
}
inline Bytes load(const File& path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    f.exceptions(std::ios::badbit | std::ios::failbit);
    const auto n = f.tellg();
    require(n > 0, "Empty output " + path.string());
    Bytes bytes(static_cast<size_t>(n));
    f.seekg(0);
    f.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
    return bytes;
}

inline void locked(const File& expected) {
    const char* token = std::getenv("ORRA_JOB_FD");
    struct stat owner{}, lock{};
    require(token && ::fstat(std::stoi(token), &owner) == 0 && ::stat(expected.c_str(), &lock) == 0 &&
            owner.st_ino == lock.st_ino && owner.st_dev == lock.st_dev, "Wrong project job lock");
}


// Issue a separate stream for each physical chart. The small book
// and its material recipes can be mounted before any high resolution page.
struct TransmissionPrecision {
    // The error limit is in channel codes at 16-bit precision, including
    // section quantization. This is a publishing limit, not a scattering law.
    uint32_t intervals{256};
    uint32_t toleranceSteps{8};
};
struct Series {
    build::OrraDagEngine& dag;
    const File base, python, issuer;
    const std::string driver;
    engine::core::ConfigRegistry& registry;
    const std::map<std::string,std::vector<File>>& inputs;
    using Type = build::NodeKind;
    std::vector<std::string> packages;
    std::vector<File> archives;
    TransmissionPrecision transmission;

    File one(const std::string& key) const {
        const auto& values=inputs.at(key);
        require(values.size()==1,"Expected one "+key);
        return values.front();
    }
    void install(Spec job) const {
        job.requiresGpuOrCompileLock=true;
        unwrap(dag.addNode(std::move(job)));
    }
    void plugin() const {
        const File sdk=one("maya");
        const auto source=File("Art/Foundry/Press/Press.cpp");
        const auto lib=sdk/"Maya.app/Contents/MacOS";
        const auto headers=sdk/"include";
        const auto object=base/"Tools/Press.o";
        const auto plugin=base/"Tools/orraPrint.bundle";
        Spec compile;
        compile.id="foundry:press-object";compile.kind=Type::CxxCompile;
        compile.inputFiles={source,source.parent_path()/"Encode.hpp","OrraMetal/Game/Environment/Print.hpp",
                            headers/"maya/MRenderUtil.h","OrraMetal/Game/Materials/Delivery/SectionTransfer.h",
                            "OrraMetal/Game/Materials/Delivery/Area.h"};
        compile.outputFiles={object};
        compile.depfilePath=base/"Tools/Press.d";
        compile.cacheVolume=build::CacheVolumeKind::ClangModules;
        compile.argv=dag.clangxxBaseArgv();
        compile.argv.insert(compile.argv.end(),{
            "-std="+dag.config().defaultCxxStd,dag.config().defaultOptFlag,
            "-arch","arm64","-ffp-contract=off","-Wall","-Wextra","-Werror",
            "-DMAC_PLUGIN","-D_BOOL","-DOSMac_","-DREQUIRE_IOSTREAM",
            "-isystem",headers.string(),"-IOrraMetal/Game","-IOrraMetal",
            "-MD","-MF",compile.depfilePath.string(),"-c",source.string(),"-o",object.string()
        });
        install(std::move(compile));
        Spec link;
        link.id="foundry:press";link.kind=Type::Link;
        link.deps={"foundry:press-object"};
        link.inputFiles={object,lib/"libOpenMaya.dylib",lib/"libOpenMayaRender.dylib"};
        link.outputFiles={plugin};
        link.argv=dag.clangxxBaseArgv();
        link.argv.insert(link.argv.end(),{"-arch","arm64","-bundle",object.string(),
            "-L"+lib.string(),"-lOpenMaya","-lOpenMayaRender","-lcompression","-lz",
            "-lFoundation","-Wl,-rpath,"+lib.string(),"-o",plugin.string()});
        install(std::move(link));
    }
    // One renderer session at a time. Order Maya explicitly in OrraDag
    // while admitting other native checks and packing concurrently.
    std::string press(size_t first,size_t end,const std::string& previous) {
        const File maya=one("maya"),arnold=one("arnold");
        const std::string side=one("side").string();
        const auto& selected=inputs.at("chart");
        const auto& scene=inputs.at("scene").at(first);
        const auto& metadata=inputs.at("metadata").at(first);
        Spec bake;
        bake.id="maya:"+inputs.at("stock").at(first).string()+":"+side;
        bake.kind=Type::CookAsset;
        bake.deps={"foundry:press"};
        if(!previous.empty())bake.deps.push_back(previous);
        bake.inputFiles={issuer,issuer.parent_path()/"Batch.py",base/"Tools/orraPrint.bundle",
            "Art/Foundry/Press/sheet.py","Art/Foundry/Press/index.py",
            "Art/Foundry/Press/Scatter.py",scene,metadata,
            maya/"Maya.app/Contents/MacOS/mayapy",arnold/"plug-ins/mtoa.bundle",
            arnold/"bin/libai.dylib",maya/"plug-ins/xgen/plug-ins/xgenToolkit.bundle"};
        for(const char* var:{"MAYA_SCRIPT_PATH","MAYA_PLUG_IN_PATH","MAYA_MODULE_PATH","PYTHONPATH",
                             "MTOA_LOCATION","MAYA_LOCATION","ARNOLD_PLUGIN_PATH"})
            if(auto* value=std::getenv(var))bake.env.emplace_back(var,value);
        bake.argv={python.string(),"-IB",issuer.string(),"bake",base.string(),"--maya",maya.string(),
                   "--side",side,"--arnold",arnold.string(),
                   "--scatter-intervals",std::to_string(transmission.intervals),
                   "--scatter-tolerance-steps",std::to_string(transmission.toleranceSteps),
                   "--budget-ms",std::to_string(dag.config().processTimeoutMs)};
        for(size_t i=first;i<end;++i){
            const auto name=selected.at(i).string();
            const auto div=name.find(':');
            require(div!=std::string::npos && name.find('/')==std::string::npos &&
                    scene==inputs.at("scene").at(i) && metadata==inputs.at("metadata").at(i),
                    "Mixed scenes in a Maya batch");
            const auto stem=File("Prints")/side/name.substr(0,div)/name.substr(div+1);
            for(const auto* suffix:{".pnt",".stamp",".receipt"})
                bake.outputFiles.push_back(base/(stem.string()+suffix));
            bake.argv.insert(bake.argv.end(),{"--chart",name});
        }
        bake.toolFingerprint="foundry-maya/"+unwrap(build::Sha256::hashFile(python)).toHex();
        const auto id=bake.id;
        install(std::move(bake));
        return id;
    }
    void sheet(size_t i,const std::string& issued) {
        const std::string side=one("side").string();
        const std::string name=inputs.at("chart").at(i).string();
        const auto div=name.find(':');
        const auto stem=File("Prints")/side/name.substr(0,div)/name.substr(div+1);
        const auto uuid=inputs.at("stock").at(i).string();
        const File tools=base/"Tools";
        const auto plane=File(stem.string()+".pnt");
        const auto stamp=File(stem.string()+".stamp");
        const auto reg=File("Stock")/side/uuid/"Registration.stk";
        const auto image=reg.parent_path()/"Chart.orck";
        const auto tag=uuid+":"+side;
        const std::string check="chart:"+tag, convert="cook:"+tag;
        if(!issued.empty()){
            Spec match;
            match.id=check;match.kind=Type::ValidateAsset;
            match.deps={"foundry:collection",issued};
            match.inputFiles={issuer,base/"Collection.json",base/plane,base/stamp,base/(stem.string()+".receipt"),
                              "Art/Foundry/Press/package.py","Art/Foundry/Press/index.py",tools/"orraPrint.bundle"};
            match.outputFiles={base/reg};
            match.argv={python.string(),"-IB",issuer.string(),"verify",base.string(),"--side",side,"--chart",name};
            match.toolFingerprint="foundry-check/"+unwrap(build::Sha256::hashFile(python)).toHex();
            install(std::move(match));
        }

        const auto rules=*engine::core::requireConfigOrThrow(engine::cooker::NativeGpuAssetCookerConfig::loadDefaultConfig(registry));
        Spec cook;
        cook.id=convert;cook.kind=Type::CookAsset;
        cook.deps={check};
        cook.inputFiles={base/plane,base/reg};
        cook.toolFingerprint="native-paired-planes/"+driver;
        for (const auto& group:registry.sourceSnapshot())
            if (group.key=="Engine/Cooker/NativeGpuAssetCooker")
            for(const auto& file:group.inputs) {
                if (fs::is_regular_file(file.file)) {
                    auto loc=file.file.lexically_relative(dag.repoRoot());
                    cook.inputFiles.push_back(loc.empty() || *loc.begin()==".."?file.file:loc);
                }
                cook.toolFingerprint+="/"+file.fingerprint;
            }
        cook.outputFiles={base/image};
        cook.inProcessFn=[=,out=base](const build::DagExecutionContext&)->build::DagResult<Unit>{
            try {
                const ::orra::stockroom::Book table(load(out/reg));
                require(table.all().size()==1,"Wrong number of printed charts");
                const auto& record=table.all().front();
                const auto bytes=plates::cook(rules,record,load(out/plane),std::stoul(side));
                return build::detail::atomicWriteBytes(out/image,bytes);
            } catch(const std::exception& e) {
                return build::dagErr<Unit>(build::DagStatus::ValidationFailed, image.string(),e.what());
            }
        };
        install(std::move(cook));

        packages.push_back(convert);
        archives.push_back(base/image);
        archives.push_back(base/stamp);
    }
    void add(uint32_t limit) {
        if(!inputs.contains("chart"))return;
        require(limit>0,"Invalid charts per session");
        plugin();
        const auto archived=::cloth_authority::dispatch(dag,base,python,driver,inputs);
        const auto& scenes=inputs.at("scene");
        std::string session;
        for(size_t first=0;first<scenes.size();){
            if(archived.at(first)){(void)sheet(first,{});++first;continue;}
            size_t end=first+1;
            while(end<scenes.size()&&!archived.at(end)&&end-first<limit&&scenes[first]==scenes[end])++end;
            session=press(first,end,session);
            for(size_t j=first;j<end;++j)sheet(j,session);
            first=end;
        }
    }
};


struct Options {
    std::string maya;
    std::string arnold;
    uint32_t side{};
    uint32_t chartsPerSession{1};
    TransmissionPrecision transmission;
    std::vector<std::string> charts;
    std::string sections;

    static ::engine::core::ConfigResult<Options>
    fromConfig(const ::engine::core::ConfigObject& obj, std::string_view path) {
        using namespace ::engine::core;
        ConfigReader reader(obj,path);
        (void)reader.requireSchemaVersion(1u);
        Options opt;
        opt.maya=reader.requireString("maya_root");
        opt.sections=reader.requireString("section_registry");
        opt.arnold=reader.requireString("arnold_root");
        opt.side=reader.requireUint("print_side",2048,8192);
        if(!std::has_single_bit(opt.side))
            reader.fail(ConfigErrorCode::RangeViolation,"print_side","Use a complete power-of-two resolution");
        if(obj.contains("charts_per_session"))
            opt.chartsPerSession=reader.requireUint("charts_per_session",1u,std::numeric_limits<uint32_t>::max());
        if(obj.contains("scatter_intervals"))
            opt.transmission.intervals=reader.requireUint("scatter_intervals",2u,65535u);
        if(obj.contains("scatter_tolerance_steps"))
            opt.transmission.toleranceSteps=reader.requireUint("scatter_tolerance_steps",0u,65535u);
        opt.charts=reader.requireStringVector("charts",0,std::numeric_limits<size_t>::max());
        if(auto r=reader.finishStrict();!r)
            return configErr<Options>(std::move(r).error());
        return configOk<Options>(std::move(opt));
    }
};

using Table=std::map<std::string,std::vector<File>>;
inline Table sources(const build::OrraDagEngine& dag,const Options& opt,const File& base, const File& issuer,
                     const File& python,const File& contacts) {
    std::vector<std::string> plan{python.string(),"-IB",issuer.string(),"plan",base.string(),
        "--contacts",contacts.string(),"--maya",opt.maya,"--arnold",opt.arnold,"--side",std::to_string(opt.side)};
    for (const auto& name:opt.charts) plan.insert(plan.end(),{"--chart",name});
    auto found=unwrap(build::ProcessRunner::run(plan,fs::current_path(),{},dag.config().processTimeoutMs,
                                               std::stoi(std::getenv("ORRA_JOB_FD"))));
    require(found.exitCode==0,"Unresolved foundry sources "+found.stderrText);
    std::istringstream lines(found.stdoutText);
    std::string line;
    Table inputs;
    while(std::getline(lines,line)) {
        const auto div=line.find('=');
        require(div!=std::string::npos && div>0 && div+1<line.size(),"Invalid registered file");
        inputs[line.substr(0,div)].emplace_back(line.substr(div+1));
    }
    require(inputs.size()==(opt.charts.empty()?3u:10u),"Unexpected material input group");
    for (const auto* group : {"collection","liquids","surfaces"})
        require(!inputs.at(group).empty(),"Missing material inputs");
    if(!opt.charts.empty())for(const auto* group:{"chart","scene","metadata","stock"})
        require(inputs.at(group).size()==opt.charts.size(),"Incomplete material selection");
    return inputs;
}

// Keep only the issued documents and the individual stock shards in the
// installation. The game streams the installed ORCK mips directly through Metal IO.
inline build::DagResult<std::string>
registerFoundry(build::OrraDagEngine& dag, ::engine::core::ConfigRegistry& registry, const File& outputDir,
                std::vector<File>& products, std::vector<std::string> upstream={}) {
    try {
        const File base=outputDir/"Foundry";
        const File root=fs::current_path(), python="/usr/bin/python3";
        const File issuer="OrraMetal/Game/Materials/Build/Foundry.py";
        const File contacts="Art/Foundry/Contacts";
        require(outputDir.is_relative() && outputDir.lexically_normal()==outputDir &&
                !outputDir.empty() && *outputDir.begin()=="Saved" &&
                fs::weakly_canonical(base)==root/base,"Use a project-relative build directory under Saved");
        locked(root/dag.config().jobLockRelPath);
        const auto opt=*::engine::core::requireConfigOrThrow(registry.loadGame<Options>("Materials/Foundry"));
        auto inputs=sources(dag,opt,base,issuer,python,contacts);
        // Bind in-process work to the actual loaded native executable.
        uint32_t capacity=0;
        (void)::_NSGetExecutablePath(nullptr,&capacity);
        std::vector<char> exe(capacity);
        require(capacity && !::_NSGetExecutablePath(exe.data(),&capacity),"No pack tool path");
        const auto driver=unwrap(build::Sha256::hashFile(fs::canonical(exe.data()))).toHex();
    const File materials = "Game/Config/Materials";
    const File index = "Collection.stk", table = "Collection.json";
    const File liquid = materials/"fluid_contact_config.json", response = materials/"fluid_responses_config.json";
    const File pairs = materials/"surface_affinities_config.json";
    std::vector<File> files;
    std::vector<std::string> producers;
    auto emit = [&](const std::string& label, const File& directory, const std::vector<File>& outputs) {
        Spec job;
        job.deps = upstream;
        job.id = "foundry:" + label;
        job.kind = build::NodeKind::CookAsset;
        job.requiresGpuOrCompileLock = true;
        job.toolFingerprint = "foundry-issuer/" + unwrap(build::Sha256::hashFile(python)).toHex();
        job.inputFiles = inputs.at(label);
        require(!job.inputFiles.empty(), "Missing " + label + " sources");
        job.inputFiles.push_back(issuer);
        job.argv = {python.string(), "-IB", issuer.string(), label, (base/directory).string()};
        if (label=="surfaces") {
            job.argv.push_back("--contacts");
            job.argv.push_back(contacts.string());
        }
        for (const auto& file : outputs) job.outputFiles.push_back(base / file);
        producers.push_back(job.id);
        files.insert(files.end(),job.outputFiles.begin(),job.outputFiles.end());
        unwrap(dag.addNode(std::move(job)));
    };
    emit("collection", {}, {index,table});
    emit("liquids", materials, {liquid,response});
    emit("surfaces", materials, {pairs});
        {
            auto chapter=::game::orra::section_build::issue(base,base/index,driver,opt.sections);
            files.push_back(chapter.outputFiles.at(0));
            producers.push_back(chapter.id);
            unwrap(dag.addNode(std::move(chapter)));
        }
        {
            // This chapter is independently authored. Read its complete source set
            // without requiring products to exist at graph construction time.
            const File site = issuer.parent_path()/"Sites/Sites.py";
            auto names = unwrap(build::ProcessRunner::run(
                {python.string(),"-IB",site.string(),"inputs",base.string()},root,{},dag.config().processTimeoutMs,
                std::stoi(std::getenv("ORRA_JOB_FD"))));
            require(names.exitCode==0,"Cannot discover biotic placements "+names.stderrText);
            std::istringstream paths(names.stdoutText);
            Spec issue;
            issue.id="foundry:biotic";
            issue.kind=build::NodeKind::CookAsset;
            issue.deps={"foundry:collection"};
            issue.toolFingerprint="foundry-placements/"+unwrap(build::Sha256::hashFile(python)).toHex();
            issue.requiresGpuOrCompileLock=true;
            for(std::string one;std::getline(paths,one);) {
                auto f=File(one);
                require(!f.empty() && f.is_relative() && f.lexically_normal()==f && *f.begin()!=".." &&
                         fs::weakly_canonical(root/f)==root/f, "Invalid site input "+one);
                issue.inputFiles.push_back(f);
            }
            require(!issue.inputFiles.empty(),"No placement sources");
            issue.outputFiles={base/"Biotic.bin"};
            issue.argv={python.string(),"-IB",site.string(),"issue",base.string()};
            files.push_back(issue.outputFiles.front());
            producers.push_back(issue.id);
            unwrap(dag.addNode(std::move(issue)));
        }

        Series series{dag,base,python,issuer,driver,registry,inputs,{},{},opt.transmission};
        series.add(opt.chartsPerSession);
        Spec check;
        check.id="foundry:verified";
        check.kind=build::NodeKind::ValidateAsset;
        check.deps=std::move(producers);
        check.deps.insert(check.deps.end(),series.packages.begin(),series.packages.end());
        check.inputFiles=files;
        check.inputFiles.insert(check.inputFiles.end(),series.archives.begin(),series.archives.end());
        const auto receipt=base/"Foundry.tsv";
        check.outputFiles={receipt};
        check.toolFingerprint="foundry-inventory/"+driver;
        check.requiresGpuOrCompileLock=true;
        check.inProcessFn=[items=check.inputFiles,base,receipt](const build::DagExecutionContext&)->build::DagResult<Unit>{
            try {
                std::string stamp;
                for(const auto& file:items) {
                    const auto hash=unwrap(build::Sha256::hashFile(file));
                    const auto size=fs::file_size(file);
                    require(size>0,"Empty material product "+file.string());
                    const auto key=file.lexically_relative(base);
                    require(!key.empty() && *key.begin()!="..","Unexpected output");
                    stamp+=hash.toHex()+"\t"+std::to_string(size)+"\t"+key.generic_string()+"\n";
                }
                return build::detail::atomicWriteText(receipt,stamp);
            } catch(const std::exception& e) {
                return build::dagErr<Unit>(build::DagStatus::ValidationFailed,receipt.string(),e.what());
            }
        };
        files=check.inputFiles;
        files.push_back(receipt);
        auto id=check.id;
        unwrap(dag.addNode(std::move(check)));
        products.insert(products.end(),files.begin(),files.end());
        return build::dagOk(std::move(id));
    } catch(const std::exception& e) {
        return build::dagErr<std::string>(build::DagStatus::ValidationFailed,"registerFoundry",e.what());
    }
}
} // namespace game::orra::foundry
