#include "zh.hpp"
#include "ra2assets/ufnt.hpp"
#include <cmath>
#include <string_view>
#include <unordered_map>
#include <vector>
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
namespace zh {
std::string translated(const std::string& text) {
    static const std::pair<const char*,const char*> entries[]={
#include "zh_table.inc"
    };
    static const std::unordered_map<std::string_view,const char*> labels(std::begin(entries),std::end(entries));
    if(text.size()==1 && text[0]>='0' && text[0]<='9') return text;
    auto it=labels.find(text);
    if(it!=labels.end()) return it->second;
    for(unsigned char c:text) if(c>=0xe0) return text;
    return {};
}
struct Face {
    std::vector<unsigned char> bytes;
    stbtt_fontinfo font{};
    bool ready=false;
    Face(){
        size_t n=0;
        auto data=static_cast<unsigned char*>(SDL_LoadFile("font_zh.ttf",&n));
        if(!data) return;
        bytes.assign(data,data+n);
        SDL_free(data);
        ready=n>64 && stbtt_InitFont(&font,bytes.data(),0);
    }
};
static Face& face(){ static Face f; return f; }
int width(const std::string& s,int h){
    auto label=translated(s);
    if(label.empty() || !face().ready) return -1;
    int w=0, longest=0;
    for(auto cp:ra2assets::UFont::decode_utf8(label)) {
        if(cp=='\n'){longest=std::max(w,longest);w=0;}
        else w+=cp<128?h/2:h;
    }
    return std::max(w,longest);
}
bool draw(SDL_Renderer* ren,ra2engine::TextureCache& cache,const std::string& s,double x,double y,double h,SDL_Color color){
    auto label=translated(s);
    if(label.empty() || !face().ready) return false;
    auto* f=&face().font;
    constexpr int px=36;
    float scale=stbtt_ScaleForMappingEmToPixels(f,px);
    double cx=x;
    for(auto cp:ra2assets::UFont::decode_utf8(label)){
        if(cp=='\n'){y+=h;cx=x;continue;}
        double advance=cp<128?h*0.5:h;
        if(cp!=' '){
            auto key="zh:"+std::to_string(cp);
            auto tex=static_cast<SDL_Texture*>(cache.peek(key));
            if(!tex){
                int w=0,bh=0,dx=0,dy=0;
                auto mask=stbtt_GetCodepointBitmap(f,scale,scale,cp,&w,&bh,&dx,&dy);
                if(mask){
                    std::vector<Uint8> rgba(w*bh*4,255);
                    for(int i=0;i<w*bh;++i) rgba[i*4+3]=mask[i];
                    stbtt_FreeBitmap(mask,nullptr);
                    tex=static_cast<SDL_Texture*>(cache.get_rgba(key,rgba.data(),w,bh));
                }
            }
            if(tex){
                int x0,y0,x1,y1;
                stbtt_GetCodepointBitmapBox(f,cp,scale,scale,&x0,&y0,&x1,&y1);
                SDL_Rect dst{int(std::round(cx+x0*h/px)),int(std::round(y+0.86*h+y0*h/px)),
                    std::max(1,int(std::round((x1-x0)*h/px))),std::max(1,int(std::round((y1-y0)*h/px)))};
                SDL_SetTextureBlendMode(tex,SDL_BLENDMODE_BLEND);
                SDL_SetTextureColorMod(tex,color.r,color.g,color.b);
                SDL_RenderCopy(ren,tex,nullptr,&dst);
            }
        }
        cx+=advance;
    }
    return true;
}
}
