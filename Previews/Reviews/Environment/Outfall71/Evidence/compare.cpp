#include <cmath>
#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <array>
#include <vector>
#include <cstdlib>

// Decoded luma, no re-exposure or spatial smoothing. Every source picture.
constexpr int W=240,H=148,N=2280;
struct Box {const char* label; int x,y,w,h;};
constexpr std::array<Box,5> zones{{
    {"jamb",65,6,75,33},
    {"door",126,60,58,24},
    {"reflection",125,105,57,26},
    {"receiving",62,100,48,30},
    {"far",6,83,46,26}
}};
struct Image {unsigned char y[H][W];};
using Pair=std::array<Image,2>;
void read(FILE* f, Image& p){
    if(std::fread(&p,sizeof p,1,f)!=1){std::fprintf(stderr,"Decode ended early\n");std::exit(2);}
}
double mae(const Image& a,const Image& b,const Box& q){
    double total=0;
    for(int y=q.y;y<q.y+q.h;y++)for(int x=q.x;x<q.x+q.w;x++)
      total+=std::abs(a.y[y][x]-b.y[y][x]);
    return total/(q.w*q.h);
}
double ac(const Image& a,const Box& q){
    double total=0;
    for(int y=q.y+1;y<q.y+q.h-1;y++)for(int x=q.x+1;x<q.x+q.w-1;x++)
      total+=std::abs(4*a.y[y][x]-a.y[y][x-1]-a.y[y][x+1]-a.y[y-1][x]-a.y[y+1][x]);
    return total/((q.w-2)*(q.h-2));
}
int main(int argc,char**argv){
    if(argc!=3)return 2;
    FILE* a=fopen(argv[1],"rb"),*b=fopen(argv[2],"rb");
    if(!a||!b)return 2;
    Pair p,old;
    Image stable;
    if(fseek(a,sizeof(Image)*1473,SEEK_SET))return 2;
    read(a,stable);
    rewind(a);
    printf("picture,time,alignment_dry,alignment_load");
    for(auto q:zones)printf(",%s_delta,%s_dry_motion,%s_load_motion,%s_dry_detail,%s_load_detail",q.label,q.label,q.label,q.label,q.label);
    printf("\n");
    for(int i=0;i<N;i++){
        read(a,p[0]);read(b,p[1]);
        if(!i)old=p;
        printf("%d,%.7f,%.7f,%.7f",i,i/60.,mae(p[0],stable,zones[0]),mae(p[1],stable,zones[0]));
        for(auto q:zones)printf(",%.7f,%.7f,%.7f,%.7f,%.7f",mae(p[0],p[1],q),mae(p[0],old[0],q),mae(p[1],old[1],q),ac(p[0],q),ac(p[1],q));
        printf("\n");
        old=p;
    }
    return (fgetc(a)==EOF&&fgetc(b)==EOF&&!ferror(a)&&!ferror(b))?0:1;
}
