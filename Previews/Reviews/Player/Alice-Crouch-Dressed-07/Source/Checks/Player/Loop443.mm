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
        for (int width:{390,1280}){
            open(width,width==390?820:854,url);
            check([js(@"vid.loop && vid.muted && checkPair() && ready && active===355") boolValue],"Valid pose");
            js(@"by('crop').click();by('joints').click();true");
            check([js(@"readColour(0)!==readColour(1) && closeUp && bones && Number(by('rate').value)===1") boolValue],"Ready with arms");
            js(@"take(373);true");
            check(until(@"active===373 && !vid.seeking"),"Reference snapshot");
            run(.22);
            js(@"window.reference=[readColour(0),readColour(1)];take(355);true");
            check(until(@"active===355 && !vid.seeking"),"Back to second");
            printf("Comparison %s\n",[js(@"JSON.stringify(reference)") UTF8String]);
            check([js(@"by('play').click();true") boolValue],"Start");
            check(until(@"live && vid.playbackRate===1 && !vid.paused && active>=250 && active<=320",55),"First play at start of selection");
            report();
            double origin=NSDate.date.timeIntervalSince1970;
            int first=900,peak=-1,last=-1;
            bool cycled=false;
            NSMutableSet *poses=[NSMutableSet set];
            while(NSDate.date.timeIntervalSince1970-origin<7.5){
                id f=js(@"active");
                check(f!=nil,"Tick");
                [poses addObject:f];
                int tick=[f intValue];
                if (tick>peak)peak=tick;
                if (tick<first)first=tick;
                if (last>490&&tick<310)cycled=true;
                if (cycled&&tick>=270&&tick<=325)break;
                last=tick;
                run(.025);
            }
            printf("View %d first %d peak %d observed labels %lu loop %d\n",width,first,peak,(unsigned long)poses.count,cycled);
            report();
            check(cycled && peak>490 && first<300,"Expected a live loop");
            js(@"by('play').click();true");
            if(!until(@"vid.paused&&!live&&!vid.seeking")){report();check(false,"Stopped");}
            js(@"by('steps').children[3].click();true");
            if(!until(@"active===373 && !vid.seeking && stamp(vid.currentTime)===373")){
                report();
                printf("Third step failure %s\n",[js(@"JSON.stringify([vid.currentTime,stamp(vid.currentTime),active,target,pending,vid.seeking,vid.paused,live,vid.readyState,seekTicket,held])") UTF8String]);
                check(false,"Third step");
            }
            run(.25);printf("Pause %s\n",[js(@"getStats()") UTF8String]);
            check([js(@"reference[0]===readColour(0) && reference[1]===readColour(1)") boolValue],"Matched pre-loop sample");
            check([js(@"window.pair=[readColour(0),readColour(1)];window.a=vid.currentTime;window.f=active;by('now').click();down();mode===1&&closeUp") boolValue],"Match seam");
            run(.3);
            check([js(@"up();mode===2 && active===f && vid.currentTime===a && pair[0]===readColour(0) && pair[1]===readColour(1)") boolValue],"Exact pre/post");
            snapshot(width==390?@"Phone443.png":@"Desk443.png");
            js(@"scrub(389);by('rate').value='0.25';by('rate').dispatchEvent(new Event('change'));true");
            if(!until(@"active===389&&!vid.seeking")){report();check(false,"Release");}
            js(@"by('play').click();true");
            check(until(@"live && vid.playbackRate===.25 && active>394 && active<415",90),"Quarter-speed advance");
            js(@"by('play').click();true");
            check(until(@"vid.paused&&!live"),"Quarter speed stopped");
            for (int s:{244,543,373,355,392,336,373}){
                js([NSString stringWithFormat:@"scrub(%d);true",s]);
                check(until([NSString stringWithFormat:@"active===%d && !vid.seeking && stamp(vid.currentTime)===%d && checkPair()",s,s]),"Scrub registration after loop");
            }
            run(.20);
            printf("After %s\n",[js(@"getStats()") UTF8String]);
            check([js(@"pair[0]===readColour(0)&&pair[1]===readColour(1)") boolValue],"Both canvases return to exactly the same step");
            web=nil;
        }
        printf("Both 390 and 1280 layouts played at 1x through the loop, paused on a registered frame and advanced at quarter speed\n");
        return 0;
    }
}
