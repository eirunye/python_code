// Per-shot light transport approximation for a portrait travel film.
// Input is a decoded RGB plate. Output is a raw RGB video stream.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>
using namespace std;
using byte_t=unsigned char;
constexpr int W=1080,H=1920,P=W*H;
constexpr float aspect=float(H)/W;
struct Camera {float x,y,push,slide,lift,water;};
const Camera shots[]={
    {.383,.334, .102, .004, .009,2},
    {.56,.404, .083, .012,-.008,.65},
    {.432,.643, .086,-.022, .019,2},
    {.68,.37,-.085, .023, .006,.72},
    {.48,.677, .093, .012, .014,2},
    {.5,.428, .09,-.015,-.01,2},
    {.498,.416,-.127, .016, .023,2},
    {.395,.573,-.147,-.008,-.015,.66}
};
struct RGB {float r,g,b;
    RGB operator+(RGB a) const {return {r+a.r,g+a.g,b+a.b};}
    RGB operator*(float k) const {return {r*k,g*k,b*k};}
};
struct Pixel {RGB rgb;float lum,near,arrival,light;};
vector<Pixel> src(P);
vector<byte_t> frame(3*P),caption(4*P),title(4*P);
float clamp01(float v){return max(0.f,min(1.f,v));}
float sq(float v){return v*v;}
float smooth(float a,float b,float v){v=clamp01((v-a)/(b-a));return v*v*(3-2*v);}
float bell(float x){return sq(max(0.f,1-sq(x)));}
void readfile(const char* path,vector<byte_t>& data){
    FILE* f=fopen(path,"rb");
    if(!f||fread(data.data(),1,data.size(),f)!=data.size()) exit(3);
    fclose(f);
}
RGB sample(float x,float y){
    x=clamp(x,0.f,W-1.001f); y=clamp(y,0.f,H-1.001f);
    int u=int(x),v=int(y);
    float a=x-u,b=y-v;
    const Pixel *p=&src[v*W+u];
    return (p[0].rgb*(1-a)+p[1].rgb*a)*(1-b)
          +(p[W].rgb*(1-a)+p[W+1].rgb*a)*b;
}
void prepare(int scene,Camera c){
    readfile("rgb",frame);readfile("caption",caption);readfile("title",title);
    for(int i=0;i<P;++i){
        float x=(i%W+.5f)/W,y=(i/W+.5f)/H;
        auto rgb=RGB{float(frame[3*i]),float(frame[3*i+1]),float(frame[3*i+2])};
        float lum=rgb.r*.24f+rgb.g*.66f+rgb.b*.1f;
        float dx=x-c.x,dy=(y-c.y)*aspect;
        float rad=sqrtf(dx*dx+dy*dy);
        float d=.22f+.74f*smooth(.20,.99,y);
        if(scene==0) d=.65f;
        if(scene==7) d=.12f+.82f*max(smooth(.59,.95,y),smooth(.26,.02,y));
        // Colour advances faster along petals, fine highlights and sun paths.
        float path=rad;
        if(scene==0) path*=1-.68f*smooth(5,95,rgb.r-rgb.g)*smooth(.56,.4,y);
        if(scene==1) path=sqrtf(.42f*dx*dx+1.35f*dy*dy);
        if(scene==2||scene==4||scene==7) path=sqrtf(dx*dx+.60f*dy*dy);
        if(scene==5) path=sqrtf(.32f*dx*dx+sq(dy+.93f*dx));
        float ripple=.034f*sinf(x*18+y*23)+.019f*cosf(y*56-x*38)+.008f*sinf(x*120+y*37);
        float delay=path*(1.02f-.26f*lum/255)+ripple*min(1.f,rad*4);
        float glow=1/(1+sq(rad*10))+.75f*bell(rad*24)
                  +.45f*bell(dy*220)*bell(dx*4);
        src[i]={rgb,lum,d,delay,glow};
    }
}
RGB overlay(RGB bg,const vector<byte_t>& plate,int x,int y,float opacity){
    if(y<0||y>=H||opacity<=0)return bg;
    const auto p=plate.data()+4*(y*W+x);
    float a=p[3]*(opacity/255);
    return bg*(1-a)+RGB{float(p[0]),float(p[1]),float(p[2])}*a;
}
byte_t pack(float value){return byte_t(clamp(value+.5f,0.f,255.f));}
// Ray projection onto a depth field with small lateral camera translation.
void row(int y,int scene, Camera c,float t,float p,float fade,float label,float end){
    float v=(y+.5f)/H;
    float k=c.push>0?p:1-p;
    float zoom=1.033f+fabs(c.push)*k;
    float progress=(t<0?-1.f:.058f+1.21f*t);
    float impulse=t>=0?expf(-t*5):0;
    float shade=1-.41f*label*bell((v-.794f)*5.2f);
    float amount=smooth(c.water,c.water+.115,v);
    float wave=sinf(y*.27f+t*4.0f)+.57f*sinf(y*.114f-t*5.4f);
    float drift=sinf(y*.065f-t*3.8f);
    int dy=int(18*sq(1-label));
    for(int x=0;x<W;x++){
        int i=y*W+x;
        float u=(x+.5f)/W,z=src[i].near;
        float f=1/(zoom+.035f*(z-.5f)*k);
        float a=(u-.5f)*f+.5f + c.slide*(p-.5f)*(.56f+z);
        float b=(v-.5f)*f+.5f + c.lift*(p-.5f)*(.56f+z);
        if(amount>0){
            float w=amount*(scene==7?1.8f:1.f);
            a+=w*(wave*.0012f+drift*.00095f);
            b+=w*(.00054f*wave+.00046f*sinf(x*.026f+y*.08f+t*4));
        }
        if(scene==7 && v>.4f){
            // Advect the surf towards shore. The rock face stays fixed.
            float sea=bell((v-.81f)*5.2f)*bell((u-.47f)*1.95f);
            float crest=bell((v-.541f+(u-.7f)*.37f)*7)*bell((u-.73f)*3.6f);
            float phase=sinf(t*1.51f-.5f);
            a+=.018f*crest*phase;
            b+=.018f*phase*crest+.013f*sea*cosf(t*2.8f-v*14);
        }
        int si=clamp(int(b*H),0,H-1)*W+clamp(int(a*W),0,W-1);
        const Pixel &px=src[si];
        RGB raw=sample(a*W-.5f,b*H-.5f);
        float lum=raw.r*.24f+raw.g*.66f+raw.b*.1f;
        float arrival=progress-px.arrival;
        float ink=smooth(-.075f,.124f,arrival);
        float monochrome=lum*.316f+4;
        RGB col=RGB{monochrome,monochrome,monochrome}*(1-ink)+raw*ink;
        float edge=bell(arrival*9.8f)*(16+lum*.35f)*(1-smooth(.64,1.2,progress));
        float fire=impulse*(px.light*165+lum*.063f)+edge;
        col=col+RGB{1,.75f,.36f}*fire;
        float vign=1-.16f*(sq(2*u-1)+sq(2*v-1));
        col=col*(shade*vign);
        col=overlay(col,caption,x,y-dy,label);
        col=overlay(col,title,x,y-int(24*(1-end)),end);
        frame[3*i]=pack(col.r*fade);
        frame[3*i+1]=pack(col.g*fade);
        frame[3*i+2]=pack(col.b*fade);
    }
}
// Short-lived glints with varying depth of field and ballistic sea spray.
void motes(Camera c,float t,float p,int scene,float fade){
    if(t<0)return;
    mt19937 rng(42+scene);
    auto rand01=[&](){return float(rng())/rng.max();};
    for(int i=0;i<(scene==7?1550:160);i++){
        bool water=i>=160;
        float age=t-rand01()*(water?4.8f:.22f);
        float life=.34f+rand01()*(water?.94f:1.25f);
        float ang=rand01()*6.283185f,speed=50+rand01()*440;
        float dx=cosf(ang)*speed,dy=sinf(ang)*speed;
        float x0=c.x*W,y0=c.y*H;
        if(water){
            x0=(.68f+rand01()*.22f)*W;
            y0=(.497f-(x0/W-.75f)*.34f)*H;
            dx=-rand01()*182;dy=-130-rand01()*268;
        }
        float radius=.7f+sq(rand01())*(water?1.3f:2.6f);
        if(age<0||age>life) continue;
        float k=c.push>0?p:1-p;
        float zoom=1.033f+fabs(c.push)*k;
        float travel=water?age:(1-expf(-2.f*age))*.5f;
        float x=W*.5f+(x0-W*.5f)*zoom+dx*travel;
        float y=H*.5f+(y0-H*.5f)*zoom+dy*travel+(water?375.f:39.f)*age*age;
        float alpha=smooth(0,.14f,age)*smooth(life,.18f,age)*fade;
        int r=int(radius*3);
        for(int j=max(0,int(y)-r);j<=min(H-1,int(y)+r);j++)
          for(int l=max(0,int(x)-r);l<=min(W-1,int(x)+r);l++){
            float s=(sq(j-y)+sq(l-x))/sq(radius);
            float glow=alpha*(water?146:199)/(1+2.5f*s);
            byte_t* pixel=frame.data()+3*(j*W+l);
            pixel[0]=pack(pixel[0]+glow);
            pixel[1]=pack(pixel[1]+glow*.82f);
            pixel[2]=pack(pixel[2]+glow*(water?.62f:.35f));
          }
    }
}
int main(int argc,char** argv){
    if(argc!=4) return 2;
    int scene=atoi(argv[1]),n=atoi(argv[2]),hit=atoi(argv[3]);
    if(scene<0||scene>7||n<=0) return 2;
    Camera c=shots[scene];
    prepare(scene,c);
    for(int j=0;j<n;j++){
        float t=(j-hit)/25.f,p=float(j)/(n-1);
        float fade=(scene==0?.38f+.62f*smooth(0,10,j):1);
        fade*=scene==7?smooth(0,14,n-1-j):1-.58f*smooth(n-6,n,j);
        float label=smooth(.07f,.41f,t)*(scene==7?smooth(2.18f,1.6f,t):smooth(n-1,n-7,j));
        float end=scene==7?smooth(1.61f,2.32f,t):0;
        #pragma omp parallel for num_threads(5) schedule(static)
        for(int y=0;y<H;y++)row(y,scene,c,t,p,fade,label,end);
        motes(c,t,p,scene,fade);
        if(fwrite(frame.data(),1,frame.size(),stdout)!=frame.size()) return 1;
    }
}
