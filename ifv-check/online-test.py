from pathlib import Path
import subprocess as sp
root=Path(__file__).resolve().parents[1]
engine=root/'mobile-src/engine'
src=(engine/'mobile_online.inc').read_text(encoding='utf8')
s=(engine/'mp/server_link.hpp').read_text(encoding='utf8')
stub=r'''
#include <cassert>
#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <algorithm>
#include <cctype>
namespace ra2mp {
''' + s[s.index("struct ServerRoom"):s.index("struct ServerHello")] + r'''
int now_ms(){return 77;}
struct LobbyBridge{void notify(std::string,std::string){}};
struct ServerLink{
 enum class State{Ready,Failed};
 State state()const{return State::Ready;}
 std::vector<ServerRoom> data;
 const auto& rooms()const{return data;}
 std::string room_title,room_password,joined,account_nick;
 void list(){}
 void authenticate(bool,std::string,std::string){}
 void join(std::string name,int){joined=name;}
};
}
struct Box{int x,y,w,h;bool contains(int a,int b)const{return a>=x&&a<x+w&&b>=y&&b<y+h;}};
namespace ra2engine{using SbRect=Box;}
namespace ra2assets{struct UFont{static std::string decode_utf8(std::string a){return a;}};}
namespace mpui{
struct Prefs{std::string server;static Prefs load(){return {};}};
struct Edit{std::string id;Box r;std::string text;size_t max;bool enabled;int ime;};
int random_u32(){return 42;}
}
struct ShellList{
 std::vector<std::string>items;std::vector<int>data;
 int top=0,sel=-1;
 void clamp_top(){}
 bool scrolls()const{return false;}
 Box strip_up(){return {};}Box strip_down(){return {};}
 void scroll(int){}
 int hit(int,int y){return (y-113)/24;}
 int rows()const{return items.size();}
 Box item_rect(int i)const{return {31,113+24*i,438,24};}
 template<class P>void draw(const P&)const{}
};
struct ShellButton{std::string name;bool enabled;int act;};
struct ShellPainter{
 mutable int locks=0;
 Box dev(int x,int y,int w,int h)const{return {x,y,w,h};}
 void fill(Box r,int,int,int)const{if(r.w==11&&r.h==8)++locks;}
 void frame(Box,bool)const{}
 void label(std::string,int,int,int,int,int)const{}
 std::string fit(std::string s,int)const{return s;}
};
struct ShellScene{ShellScene(int,int,int,int){}};
struct MpLobbyScene{
 enum{ONLINE};
 static inline std::unique_ptr<ra2mp::ServerLink> captured;
 static ShellScene*host(int,int,int,int,std::unique_ptr<ra2mp::ServerLink> l,bool){captured=std::move(l);return nullptr;}
};
struct Test {
 int rules_=0,no_audio_=0,art_=0,PAGE_MAIN=0;
 ShellScene*next_=nullptr;
 std::vector<mpui::Edit> edits_;std::string status_;
 void set_focus(int){} void connect(){}
 ShellButton btn(int,std::string n,bool b,int a)const{return {n,b,a};}
'''
def part(a,b):
 i=src.index(a);return src[i:src.index(b,i)].replace('override','')
stub+=part('    using Link','    void connect()').replace('    using Event=ra2mp::ServerEvent;','')
stub+=part('    void page(Page','public:')
stub+=part('    std::vector<ShellButton> buttons','    void body_pan')
stub+=src[src.index('    void draw_body'):].replace('override','').replace('ra2engine::TextureCache&','int')
stub+=r'''
int main(){
 Test t;t.page(t.Login);assert(t.edits_.size()==2&&t.edits_[1].ime==4);
 t.press(t.Toggle);assert(t.edits_.size()==3);
 t.edits_[0].text="demo";t.edits_[1].text="12345678";t.press(t.Submit);assert(!t.waiting_);
 t.link_->data={{"","open","a","map",1,4,false,false},{"","locked","b","map",2,4,false,true}};
 t.page(t.Rooms);ShellPainter p;t.draw_body(p,0);assert(p.locks==1);
 t.edits_[0].text="locked";t.edit_changed(0);assert(t.list_.data.size()==1&&t.list_.data[0]==1);
 t.body_modal(50,120);std::swap(t.link_->data[0],t.link_->data[1]);t.rebuild();assert(t.selected()->pw);
 t.press(t.Join);assert(t.page_==t.Unlock);t.press(t.Submit);assert(!t.waiting_);
 t.edits_[1].text="key";t.press(t.Submit);assert(t.link_->joined=="locked"&&t.link_->room_password=="key");
 Test u;u.page(u.Rooms);u.press(u.Open);u.edits_[0].text="abc";u.press(u.Toggle);assert(u.edits_[0].text=="abc");
 u.press(u.Submit);assert(u.link_);u.edits_[1].text="secret";u.press(u.Submit);
 assert(MpLobbyScene::captured->room_title=="abc"&&MpLobbyScene::captured->room_password=="secret");
 Test v;v.page(v.Rooms);v.press(v.Open);v.edits_[0].text="public";v.press(v.Submit);
 assert(MpLobbyScene::captured->room_password.empty());
 std::cout<<"PASS login, registration mismatch, locked row, search/reorder, password prompt, join, private/public creation\n";
}
'''
out=root/'ifv-check/sim'
out.mkdir(exist_ok=True)
cpp=out/'online-mock.cpp'
cpp.write_text(stub,encoding='utf8')
cc=next(root.glob('toolchain/llvm-mingw-*/bin/clang++.exe'))
exe=cpp.with_suffix('.exe')
sp.run([cc,'-std=c++17','-static',cpp,'-o',exe],check=True)
sp.run([exe],check=True)
