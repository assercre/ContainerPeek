#pragma once
// Exercise the production mesh builder independently of a live graphics device.
#define PEEK_MENU_BATCH_TEST
namespace mce {
struct Color {
    unsigned rgb{}; float r{},g{},b{};
    Color(unsigned n):rgb(n),r(((n>>16)&255)/255.f),g(((n>>8)&255)/255.f),b((n&255)/255.f){}
    Color(float,float,float,float){}
};
enum class PrimitiveMode {QuadList};
struct RenderMaterialGroup {static int common(){return 0;}};
struct MaterialPtr {
    static inline bool present=false,placeholder=false;
    struct Info {struct Ref{bool get(){return !placeholder;}}mPtr;};
    struct Resource{Info info;Info* get(){return present?&info:nullptr;}}mRenderMaterialInfoPtr;
    MaterialPtr(int,HashedString s){assert(std::string_view(s.s)=="ui_fill_gradient");}
};
}
struct RecordedRect {
    float l,t,r,b,alpha;unsigned color;
    bool operator==(RecordedRect const&)const=default;
};
struct ScreenContext {
    struct Stack {
        std::array<std::array<float,4>,4> matrix{};
        auto top(){struct Top {decltype(matrix)* _m;};return Top{&matrix};}
        Stack* stack=this;
        bool empty(){return false;}
        Stack(){matrix[3][3]=1.f;}
    } projection;
    struct {Stack* projectionMatrixStack;} camera{&projection};
    struct {int mBufferResourceService{};} tessellator;
    int currentShaderColor=0;
    unsigned meshes=0;
    bool recording=false;
    std::vector<RecordedRect> pixels;
    std::vector<size_t> textBoundaries;
    void reset(){
        assert(!currentShaderColor);
        meshes=0;pixels.clear();textBoundaries.clear();
    }
};
struct Tessellator {
    unsigned tint=0;float alpha=0;
    struct Point {float x,y,alpha;unsigned color;};
    std::vector<Point> points;
    size_t expected=0;
    Tessellator(int){}
    void begin(int,mce::PrimitiveMode,int n,bool){expected=n;points.reserve(n);}
    void color(float r,float g,float b,float a){
        tint=(unsigned(std::round(r*255))<<16)|(unsigned(std::round(g*255))<<8)|unsigned(std::round(b*255));
        alpha=a;
    }
    void vertex(float x,float y,float z){
        assert(!z && std::isfinite(x+y) && points.size()<expected && alpha>=0 && alpha<=1);
        points.push_back({x,y,alpha,tint});
    }
};
struct OffscreenCaptureDescription{};
namespace peek::camera {
struct WhiteInk {
    int& target;
    explicit WhiteInk(int& n):target(n){assert(n==0);n=1;}
    ~WhiteInk(){target=0;}
};
}
namespace MeshHelpers {
inline void renderMeshImmediately(ScreenContext& screen,Tessellator& mesh,mce::MaterialPtr&,OffscreenCaptureDescription){
    assert(screen.currentShaderColor==1 && mesh.points.size()==mesh.expected && mesh.expected%4==0);
    ++screen.meshes;
    for(size_t i=0;i<mesh.expected;i+=4){
        auto* p=mesh.points.data()+i;
        for(int j=1;j<4;++j)assert(p[j].alpha==p->alpha && p[j].color==p->color);
        assert(p[0].x==p[1].x && p[2].x==p[3].x && p[1].x<p[2].x);
        assert(p[0].y==p[3].y && p[1].y==p[2].y && p[0].y<p[1].y);
        if(screen.recording)screen.pixels.push_back({p->x,p->y,p[2].x,p[2].y,p->alpha,p->color});
    }
}
}
