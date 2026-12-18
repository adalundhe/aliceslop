#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Game/Materials/Build/Foundry.hpp"
#include "Game/Runtime/ProjectConfig.hpp"
namespace {
namespace fs=std::filesystem;
using namespace game::orra::foundry;
int run(int argc,char** argv) {
    require(argc>=2&&std::getenv("ORRA_JOB_FD"),"Run inside the project lock with a directory under Saved");
    auto config=game::orra::runtime::projectRegistry(
          [](std::string_view v){return build::Sha256::hashString(v).toHex();},fs::current_path()/"OrraMetal");
    build::OrraDagEngine dag;
    unwrap(dag.initializeFromConfig(fs::current_path(),*config));
    std::vector<File> products;
    const auto id=unwrap(registerFoundry(dag,*config,argv[1],products));
    std::vector<std::string> targets;
    for(int i=2;i<argc;i++)targets.push_back(argv[i]);
    // A selected precursor warms the very same graph used to package.
    // An absent target means issue its complete verified inventory.
    if (targets.empty())targets.push_back(id);
    const auto stats=unwrap(dag.execute(targets));
    for (const auto& node:stats.nodeResults) {
        std::cout<<node.id<<" executed="<<node.executed<<" cached="<<node.cacheHit
                 <<" published="<<node.cachePublished<<" skipped="<<node.earlyCutoffSkip
                 <<" us="<<node.durationUs<<" restored="<<node.bytesRestored
                 <<" digest="<<node.outputContentDigest.toHex()<<"\n"
                 <<node.stdoutLog<<node.stderrLog;
        require(node.cacheHit || (node.executed && node.cachePublished),"Unstable source "+node.id);
    }
    std::cout<<"Total "<<stats.totalNodes<<" executed "<<stats.executedNodes
             <<" hits "<<stats.casHits<<" failed "<<stats.failedNodes<<" ms "<<stats.totalMs<<"\n";
    require(stats.failedNodes==0,"Failed foundry nodes");
    if(targets.size()==1 && targets.front()==id) {
        uint64_t bytes=0;
        for(const auto& name:products) {
            auto size=fs::file_size(name);
            require(size && fs::is_regular_file(name),"Empty deliverable "+name.string());
            bytes+=size;
            std::cout<<"Issued "<<name.generic_string()<<" "<<size<<" "<<unwrap(build::Sha256::hashFile(name)).toHex()<<"\n";
        }
        std::cout<<"Baked "<<products.size()<<" files, "<<bytes<<" bytes\n";
    }
    return 0;
}
}
int main(int argc,char**argv){
    @autoreleasepool {
        try{return run(argc,argv);}
        catch(const std::exception&e){std::cerr<<"Foundry: "<<e.what()<<"\n";return 1;}
    }
}
