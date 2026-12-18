#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
static void run(double s) {
    auto t=NSDate.date.timeIntervalSince1970+s;
    while (NSDate.date.timeIntervalSince1970<t) {
        @autoreleasepool {
            [NSRunLoop.mainRunLoop runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:.012]];
        }
    }
}
static void check(bool ok, const char* why) {
 if (!ok){fprintf(stderr,"FAILED %s\n",why);exit(2);}
}
static WKWebView *web;
static NSWindow *pane;
static id js(NSString *s) {
    __block bool done=false;
    __block id val=nil;
    [web evaluateJavaScript:s completionHandler:^(id t,NSError *e){
        if(e)fprintf(stderr,"JS error: %s\n",e.description.UTF8String);
        val=t;done=true;
    }];
    for(int i=0;i<250&&!done;i++)run(.015);
    check(done,"Script deadline");
    return val;
}
static bool until(NSString *s,int maxloops=100){
    for (int i=0;i<maxloops;i++){if([js(s) boolValue])return true;run(.025);}
    return false;
}
static void report(){
    NSString *s=js(@"JSON.stringify([window.innerWidth,document.body.scrollWidth,document.querySelector('#message').textContent,document.querySelector('#frame').textContent,document.querySelector('video').readyState,document.querySelector('video').seeking,document.querySelector('video').currentTime,document.querySelector('video').duration,document.body.dataset.mode,document.visibilityState,document.querySelector('video').networkState,document.querySelector('video').currentSrc.slice(0,30),window.held])");
    printf("%s\n",s.UTF8String);
}
static void snapshot(NSString *name) {
    __block bool done=false;
    WKSnapshotConfiguration *c=[WKSnapshotConfiguration new];
    c.afterScreenUpdates=YES;
    c.snapshotWidth=@(web.bounds.size.width);
    [web takeSnapshotWithConfiguration:c completionHandler:^(NSImage *img,NSError *e){
        if(e)fprintf(stderr,"SNAP error: %s\n",e.description.UTF8String);
        if(img){
            auto rep=[[NSBitmapImageRep alloc]initWithCGImage:[img CGImageForProposedRect:nullptr context:nil hints:nil]];
            auto bytes=[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
            check([bytes writeToFile:name atomically:YES],"PNG");
        }
        done=true;
    }];
    for(int i=0;i<125&&!done;i++)run(.015);
}
static void open(int w,int h,NSURL *url){
    WKWebViewConfiguration *config=[WKWebViewConfiguration new];
    config.mediaTypesRequiringUserActionForPlayback=WKAudiovisualMediaTypeNone;
    config.websiteDataStore=WKWebsiteDataStore.nonPersistentDataStore;
    NSString *flag=@"window.held=[];addEventListener('error',e=>window.held.push(e.message??e.type));for(const key of ['error','suspend','play','pause','loadedmetadata','loadeddata','canplay','abort','stalled'])document.addEventListener(key,e=>{if(e.target.tagName==='VIDEO')window.held.push([e.type,e.target.error?.message])},true)";
    [config.userContentController addUserScript:[[WKUserScript alloc] initWithSource:flag injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:YES]];
    if(pane){[pane orderOut:nil];[pane close];pane=nil;}
    pane=[[NSWindow alloc]initWithContentRect:NSMakeRect(-5000,-5000,w,h) styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
    [pane setReleasedWhenClosed:NO];
    pane.ignoresMouseEvents=YES;
    pane.hasShadow=NO;
    pane.excludedFromWindowsMenu=YES;
    [pane setFrameOrigin:NSMakePoint(-5000,-5000)];
    config.preferences.javaScriptCanOpenWindowsAutomatically=NO;
    web=[[WKWebView alloc]initWithFrame:NSMakeRect(0,0,w,h) configuration:config];
    pane.contentView=web;
    [web loadFileURL:url allowingReadAccessToURL:url];
    for(int i=0;i<325 && (web.loading||web.estimatedProgress<1);i++)run(.02);
    check([js(@"!!document.querySelector('#frame')") boolValue],"Could not load offline file");
    auto ok=until(@"document.querySelector('#frame').textContent.startsWith('F355')",68);
    if(!ok){
        report();
        js(@"document.querySelector('#play').click();true");
        ok=until(@"document.querySelector('video').readyState>=2",60);
        report();
        js(@"typeof scrub==='function' && scrub(355);true");
        if(ok)ok=until(@"document.querySelector('#frame').textContent.startsWith('F355')",50);
    }
    report();
    check(ok,"F355 not ready");
    check([js(@"document.body.scrollWidth<=window.innerWidth+1 && !document.querySelector('#src').error") boolValue],"Width or video decode");
    id res=js(@"window.readColour=i=>{const p=ctx[i].getImageData(0,0,944,720).data;let rgb=0,n=0;for(let j=0;j<p.length;j+=16){rgb=(rgb+p[j]*73+p[j+1]*17+p[j+2])%2147483647;if(p[j+1]>20)n++;}return n>10000?rgb:0};window.checkPair=()=>readColour(0)>0&&readColour(1)>0&&readColour(0)!==readColour(1);checkPair()");
    js(@"window.getStats=()=>JSON.stringify([vid.readyState,vid.currentTime,vid.paused,vid.seeking,active,document.visibilityState,cvs.map((cv,i)=>[...ctx[i].getImageData(355,443,1,1).data,readColour(i)])]);true");
    auto printStats=[](){printf("pixels %s\n",[js(@"getStats()") UTF8String]);};
    printStats();
    snapshot(@"Initial443.png");
    if(![res boolValue]){
        run(.38); printStats();
        if(![js(@"checkPair()") boolValue]){
            js(@"draw(active);true");
            printStats();
        }
        if(![js(@"checkPair()") boolValue]){
            js(@"vid.style.opacity='1';vid.style.width='180px';vid.style.height='102px';vid.style.zIndex='3';scrub(356);true");
            run(.28);
            js(@"scrub(355);true");
            run(.24); js(@"draw(active);true");printStats();
            snapshot(@"Show443.png");
        }
        if(![js(@"checkPair()") boolValue]){
            check(NSMaxX([pane frame])<-2000,"Verification window should stay offscreen");
            [pane orderBack:nil];
            run(.28);js(@"draw(active);true");printStats();
            snapshot(@"Placed443.png");
        }
        if(![js(@"checkPair()") boolValue]){
            js(@"vid.play();true");
            run(.38);js(@"scrub(355);true");
            run(.31);js(@"draw(active);true");printStats();
            snapshot(@"Played443.png");
        }
        js(@"vid.removeAttribute('style');true");
    }
    check([js(@"checkPair()") boolValue],"Both canvases must contain distinct footage");
}
int main(int argc,const char **argv){
    @autoreleasepool {
        check(argc==2,"file");
        setvbuf(stdout,nullptr,_IONBF,0);
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
        [NSApp finishLaunching];
        NSURL *url=[NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[1]]];
        open(1280,854,url);
        check([js(@"mode===0 && !bones && target===355") boolValue],"Desktop defaults");
        snapshot(@"Desk443.png");
        check([js(@"window.a=readColour(1);by('joints').click();bones && a!==readColour(1)") boolValue],"Overlay on");
        snapshot(@"Layer443.png");
        check([js(@"window.jointSample=readColour(1);by('crop').click();closeUp && readColour(1)!==jointSample && bones") boolValue],"Arm crop");
        snapshot(@"Close443.png");
        check([js(@"by('crop').click();!closeUp && readColour(1)===jointSample") boolValue],"Crop released");
        check([js(@"by('joints').click();a===readColour(1)") boolValue],"Overlay off");
        check([js(@"by('prev').click();true") boolValue]&&until(@"active===354 && !vid.seeking && readColour(1)!==a"),"Reverse one frame");
        printf("Prev %s\n",[js(@"getStats()") UTF8String]);
        check([js(@"by('next').click();true") boolValue]&&until(@"active===355 && !vid.seeking && readColour(1)===a"),"Return to same frame");
        for (int n:{0,1,3,4,5,2}){
            js([NSString stringWithFormat:@"by('steps').children[%d].click();true",n]);
            check(until([NSString stringWithFormat:@"!vid.seeking && active===times[%d][0] && by('steps').children[%d].getAttribute('aria-current')==='true' && checkPair()",n,n]),"Jump");
        }
        check([js(@"for(const z of [1,.25,.5]){by('rate').value=String(z);by('rate').dispatchEvent(new Event('change'));if(vid.playbackRate!==z)throw Error('speed')};true") boolValue],"Rates");
        check([js(@"for(let k=244;k<=405;k+=7){by('time').value=k;by('time').dispatchEvent(new Event('input'))};true") boolValue]&&until(@"active===405&&!vid.seeking&&stamp(vid.currentTime)===405"),"Seek burst");
        check([js(@"by('play').click();true") boolValue],"Play request");
        auto played=until(@"active>415 && !vid.paused && live",70);
        report();
        js(@"by('play').click();true");
        if(!played) fprintf(stderr,"NO PLAYBACK IN HIDDEN WEBVIEW\n");
        check(until(@"vid.paused&&!live"),"Pause");
        js(@"by('time').value='543';by('time').dispatchEvent(new Event('input'));true");
        check(until(@"active===543&&!vid.seeking&&checkPair()"),"Last frame");
        js(@"by('next').click();true");
        check(until(@"active===543&&!vid.seeking&&checkPair()"),"No final overrun");
        js(@"by('time').value='244';by('time').dispatchEvent(new Event('input'));true");
        check(until(@"active===244&&!vid.seeking&&checkPair()"),"First frame");
        web=nil;
        open(390,820,url);
        check([js(@"mode===2 && by('right').clientWidth>=350 && by('left').clientWidth===0") boolValue],"Mobile");
        snapshot(@"Phone443.png");
        check([js(@"by('crop').click();closeUp && checkPair() && document.body.scrollWidth<=window.innerWidth+1") boolValue],"Detail");
        snapshot(@"Detail443.png");
        check([js(@"window.w=by('right').clientWidth;down();mode===1&&by('left').clientWidth===w") boolValue],"Earlier hand");
        check([js(@"up();mode===2&&by('right').clientWidth===w") boolValue],"Later release");
        check([js(@"by('both').click();by('joints').click();mode===0 && by('right').clientWidth>145 && by('left').clientWidth>145 && document.body.scrollWidth<=window.innerWidth+1") boolValue],"Mobile pair");
        snapshot(@"Tiles443.png");
        check([js(@"by('old').click();down();mode===2 && hold===1") boolValue],"Revised hold");
        check([js(@"window.dispatchEvent(new Event('blur'));mode===1 && hold===null") boolValue],"Missed release");
        web=nil;
        printf("2 sizes, six exact jumps, frame and scrub, hold and overlay checks passed, playback %s\n",played?"advanced":"unverified");
        return played?0:3;
    }
}
