#pragma once
#include "texture_cache.hpp"
#include <SDL.h>
namespace zh {
std::string translated(const std::string&);
int width(const std::string&,int);
bool draw(SDL_Renderer*,ra2engine::TextureCache&,const std::string&,double,double,double,SDL_Color);
}
