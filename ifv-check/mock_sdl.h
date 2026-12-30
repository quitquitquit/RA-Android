#pragma once
struct SDL_Rect{int x,y,w,h;};
struct SDL_Point{int x,y;};
struct SDL_Renderer{int r=0,g=0,b=0,count=0;SDL_Point a{},end{},points[14]{};int num_points=0;};
inline void SDL_SetRenderDrawColor(SDL_Renderer* p,int r,int g,int b,int){p->r=r;p->g=g;p->b=b;}
inline void SDL_RenderDrawLine(SDL_Renderer* p,int x,int y,int a,int b){p->a={x,y};p->end={a,b};p->count++;}
inline void SDL_RenderDrawRect(SDL_Renderer*,SDL_Rect*){}
inline void SDL_RenderDrawPoint(SDL_Renderer* p,int x,int y){if(p->num_points<14)p->points[p->num_points++]={x,y};++p->count;}
inline void SDL_RenderFillRect(SDL_Renderer* p,SDL_Rect*){++p->count;}
