#include <SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>
#include <fstream>
#include <vector>
#include <random>
#include <chrono>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <netdb.h>

namespace {
constexpr int SW=512, SH=384;
constexpr float PI=3.1415926535f, GRAVITY=760.f;
constexpr int NET_PORT=42816;
struct V { float x=0,y=0; V operator+(V b)const{return{x+b.x,y+b.y};} V operator-(V b)const{return{x-b.x,y-b.y};} V operator*(float n)const{return{x*n,y*n};} };
float clampf(float x,float a,float b){return std::max(a,std::min(b,x));}
float length(V a){return std::sqrt(a.x*a.x+a.y*a.y);}
V norm(V a){float n=length(a);return n>0.001f?a*(1.f/n):V{1,0};}

struct Player { V p,v; float angle=0,boost=100; bool grounded=false; int side=0; };
struct Frame { V ball,bv; Player cars[2]; };
enum Phase : uint8_t { PLAYING=0, REPLAY=1, FINISHED=2 };
struct Match { Frame f; int score[2]{0,0}; float seconds=90; Phase phase=PLAYING; bool overtime=false; float replayTime=0; std::vector<Frame> history,clip; float clipClock=0; };
struct Controls { bool left=false,right=false,jump=false,boost=false,rollL=false,rollR=false,menu=false,confirm=false,back=false,up=false,down=false; };

// A tiny built-in 5x7 font keeps the game asset-free and crisp at 512x384.
using Glyph=std::array<uint8_t,7>;
Glyph glyph(char c){
    static const Glyph blank{};
    switch(c){
    case 'A':return{14,17,17,31,17,17,17}; case 'B':return{30,17,17,30,17,17,30}; case 'C':return{14,17,16,16,16,17,14};
    case 'D':return{30,17,17,17,17,17,30}; case 'E':return{31,16,16,30,16,16,31}; case 'F':return{31,16,16,30,16,16,16};
    case 'G':return{14,17,16,23,17,17,15}; case 'H':return{17,17,17,31,17,17,17}; case 'I':return{14,4,4,4,4,4,14};
    case 'J':return{7,2,2,2,18,18,12}; case 'K':return{17,18,20,24,20,18,17}; case 'L':return{16,16,16,16,16,16,31};
    case 'M':return{17,27,21,21,17,17,17}; case 'N':return{17,25,21,19,17,17,17}; case 'O':return{14,17,17,17,17,17,14};
    case 'P':return{30,17,17,30,16,16,16}; case 'Q':return{14,17,17,17,21,18,13}; case 'R':return{30,17,17,30,20,18,17};
    case 'S':return{15,16,16,14,1,1,30}; case 'T':return{31,4,4,4,4,4,4}; case 'U':return{17,17,17,17,17,17,14};
    case 'V':return{17,17,17,17,17,10,4}; case 'W':return{17,17,17,21,21,21,10}; case 'X':return{17,17,10,4,10,17,17};
    case 'Y':return{17,17,10,4,4,4,4}; case 'Z':return{31,1,2,4,8,16,31};
    case '0':return{14,17,19,21,25,17,14}; case '1':return{4,12,4,4,4,4,14}; case '2':return{14,17,1,2,4,8,31};
    case '3':return{30,1,1,14,1,1,30}; case '4':return{2,6,10,18,31,2,2}; case '5':return{31,16,16,30,1,1,30};
    case '6':return{14,16,16,30,17,17,14}; case '7':return{31,1,2,4,8,8,8}; case '8':return{14,17,17,14,17,17,14};
    case '9':return{14,17,17,15,1,1,14}; case ':':return{0,4,4,0,4,4,0}; case '.':return{0,0,0,0,0,6,6};
    case ',':return{0,0,0,0,4,4,8}; case '-':return{0,0,0,31,0,0,0}; case '+':return{0,4,4,31,4,4,0};
    case '/':return{1,2,2,4,8,8,16}; case '!':return{4,4,4,4,4,0,4}; case '?':return{14,17,1,2,4,0,4};
    case '\'':return{4,4,2,0,0,0,0}; case '(':return{2,4,8,8,8,4,2}; case ')':return{8,4,2,2,2,4,8};
    case '%':return{17,2,4,8,17,0,0}; case '&':return{12,18,20,8,21,18,13}; case '_':return{0,0,0,0,0,0,31};
    case ' ':return blank; default:return blank;
    }
}
void color(SDL_Renderer*r,uint8_t a,uint8_t b,uint8_t c,uint8_t d=255){SDL_SetRenderDrawColor(r,a,b,c,d);}
void box(SDL_Renderer*r,int x,int y,int w,int h,uint8_t a,uint8_t b,uint8_t c){color(r,a,b,c);SDL_Rect q{x,y,w,h};SDL_RenderFillRect(r,&q);}
void outline(SDL_Renderer*r,int x,int y,int w,int h,uint8_t a,uint8_t b,uint8_t c){color(r,a,b,c);SDL_Rect q{x,y,w,h};SDL_RenderDrawRect(r,&q);}
void text(SDL_Renderer*r,int x,int y,const std::string&s,int scale,uint8_t a=235,uint8_t b=244,uint8_t c=220){color(r,a,b,c);int ox=x;for(char cc:s){if(cc=='\n'){y+=8*scale;x=ox;continue;}Glyph g=glyph(char(std::toupper(static_cast<unsigned char>(cc))));for(int yy=0;yy<7;yy++)for(int xx=0;xx<5;xx++)if(g[yy]&(1<<(4-xx))){SDL_Rect q{x+xx*scale,y+yy*scale,scale,scale};SDL_RenderFillRect(r,&q);}x+=6*scale;}}
int textWidth(const std::string&s,int scale){return int(s.size())*6*scale;}
void line(SDL_Renderer*r,int x,int y,int xx,int yy,uint8_t a,uint8_t b,uint8_t c){color(r,a,b,c);SDL_RenderDrawLine(r,x,y,xx,yy);}
void disk(SDL_Renderer*r,int cx,int cy,int rad,uint8_t a,uint8_t b,uint8_t c){color(r,a,b,c);for(int y=-rad;y<=rad;y++){int dx=int(std::sqrt(float(rad*rad-y*y)));SDL_RenderDrawLine(r,cx-dx,cy+y,cx+dx,cy+y);}}
void polygon(SDL_Renderer*r,const std::vector<V>&p,uint8_t a,uint8_t b,uint8_t c){
    if(p.size()<3)return;float miny=p[0].y,maxy=p[0].y;for(auto q:p){miny=std::min(miny,q.y);maxy=std::max(maxy,q.y);}color(r,a,b,c);
    for(int y=int(miny);y<=int(maxy);++y){std::vector<float> xs;for(size_t i=0;i<p.size();++i){V p1=p[i],p2=p[(i+1)%p.size()];if((p1.y<=y&&p2.y>y)||(p2.y<=y&&p1.y>y)){float t=(y-p1.y)/(p2.y-p1.y);xs.push_back(p1.x+t*(p2.x-p1.x));}}std::sort(xs.begin(),xs.end());for(size_t i=0;i+1<xs.size();i+=2)SDL_RenderDrawLine(r,int(xs[i]),y,int(xs[i+1]),y);}
    color(r,a,b,c);for(size_t i=0;i<p.size();++i)SDL_RenderDrawLine(r,int(p[i].x),int(p[i].y),int(p[(i+1)%p.size()].x),int(p[(i+1)%p.size()].y));
}
V rotateLocal(V p,float a){return{p.x*std::cos(a)-p.y*std::sin(a),p.x*std::sin(a)+p.y*std::cos(a)};}

const std::array<const char*,18> brands={"FORD GT","PORSCHE 911","NISSAN GT-R","TOYOTA SUPRA","HONDA NSX","SUBARU WRX","MAZDA RX-7","CHEVY CORVETTE","DODGE VIPER","BMW M3","MERCEDES AMG GT","AUDI R8","LAMBORGHINI EVO","FERRARI 488","MCLAREN 720S","VW GOLF GTI","LOTUS EVIJA","ASTON MARTIN VANTAGE"};
const std::array<const char*,4> cheers={"ORANGUTAN FLEX","BANANA BURST","VINE SWING","CANOPY BOUNCE"};
const std::array<std::array<uint8_t,3>,12> paints={{{255,112,62},{255,195,58},{236,81,105},{174,104,239},{71,178,239},{69,220,197},{104,220,123},{223,235,218},{149,164,180},{40,53,67},{255,231,141},{178,107,68}}};

struct NetInput { int8_t drive=0,roll=0; uint8_t jump=0,boost=0; };
struct WireState { uint8_t phase=0,s0=0,s1=0; float seconds=90; Frame f{}; };
class Netplay {
public:
    int fd=-1;bool host=false,connected=false; sockaddr_in peer{}; NetInput remote{}; WireState latest{}; bool haveState=false; float helloTime=0,sendTime=0; std::string error;
    void close(){if(fd>=0)::close(fd);fd=-1;connected=false;haveState=false;}
    bool openHost(){close();fd=::socket(AF_INET,SOCK_DGRAM,0);if(fd<0){error="SOCKET FAILED";return false;}int fl=fcntl(fd,F_GETFL,0);fcntl(fd,F_SETFL,fl|O_NONBLOCK);sockaddr_in local{};local.sin_family=AF_INET;local.sin_port=htons(NET_PORT);local.sin_addr.s_addr=INADDR_ANY;if(::bind(fd,reinterpret_cast<sockaddr*>(&local),sizeof(local))<0){error="PORT BUSY";close();return false;}host=true;error.clear();return true;}
    bool openJoin(const std::string&ip){close();fd=::socket(AF_INET,SOCK_DGRAM,0);if(fd<0){error="SOCKET FAILED";return false;}int fl=fcntl(fd,F_GETFL,0);fcntl(fd,F_SETFL,fl|O_NONBLOCK);host=false;peer={};peer.sin_family=AF_INET;peer.sin_port=htons(NET_PORT);if(inet_pton(AF_INET,ip.c_str(),&peer.sin_addr)!=1){error="BAD IP ADDRESS";close();return false;}error.clear();return true;}
    static NetInput pack(const Controls&c){NetInput n;n.drive=int8_t(int(c.right)-int(c.left));n.roll=int8_t(int(c.rollR)-int(c.rollL));n.jump=c.jump;n.boost=c.boost;return n;}
    void pump(float dt,const NetInput&mine,const Match&m){if(fd<0)return;char buf[sizeof(WireState)+8];while(true){sockaddr_in from{};socklen_t fl=sizeof(from);ssize_t n=recvfrom(fd,buf,sizeof(buf),0,reinterpret_cast<sockaddr*>(&from),&fl);if(n<1)break;uint8_t kind=uint8_t(buf[0]);if(host){if(kind==1||kind==2){peer=from;connected=true;if(kind==2&&n>=int(sizeof(NetInput)+1))std::memcpy(&remote,buf+1,sizeof(remote));}}else if(kind==3&&n>=int(sizeof(WireState)+1)){std::memcpy(&latest,buf+1,sizeof(latest));haveState=true;connected=true;}}
        if(host){if(connected&&sendTime<=0){WireState w;w.phase=m.phase;w.s0=uint8_t(m.score[0]);w.s1=uint8_t(m.score[1]);w.seconds=m.seconds;w.f=m.f;buf[0]=3;std::memcpy(buf+1,&w,sizeof(w));sendto(fd,buf,sizeof(w)+1,0,reinterpret_cast<sockaddr*>(&peer),sizeof(peer));sendTime=.033f;}else sendTime-=dt;}
        else{helloTime-=dt;if(helloTime<=0&&!connected){buf[0]=1;sendto(fd,buf,1,0,reinterpret_cast<sockaddr*>(&peer),sizeof(peer));helloTime=.5f;}buf[0]=2;std::memcpy(buf+1,&mine,sizeof(mine));sendto(fd,buf,sizeof(mine)+1,0,reinterpret_cast<sockaddr*>(&peer),sizeof(peer));}
    }
    static std::string localAddress(){ifaddrs* all=nullptr;if(getifaddrs(&all)!=0)return"FIND WIFI IP";std::string out="NO WIFI";for(ifaddrs*i=all;i;i=i->ifa_next){if(!i->ifa_addr||i->ifa_addr->sa_family!=AF_INET)continue;auto*a=reinterpret_cast<sockaddr_in*>(i->ifa_addr);std::string name=i->ifa_name;if(name=="lo")continue;char ip[INET_ADDRSTRLEN]{};if(inet_ntop(AF_INET,&a->sin_addr,ip,sizeof(ip))){out=ip;break;}}freeifaddrs(all);return out;}
};

class Audio {
public:
    double t=0;bool enabled=true;float volume=.15f;
    static void callback(void*ud,Uint8*stream,int len){Audio*a=static_cast<Audio*>(ud);int16_t*out=reinterpret_cast<int16_t*>(stream);int count=len/2;static const float melody[16]={659.25f,0,783.99f,987.77f,783.99f,659.25f,523.25f,659.25f,587.33f,0,783.99f,880.f,783.99f,587.33f,493.88f,0};static const float bass[8]={130.81f,130.81f,196.f,196.f,146.83f,146.83f,220.f,196.f};for(int i=0;i<count;i++){float v=0;if(a->enabled){double sec=a->t;int step=int(sec*7.8666667)%16;float f=melody[step];double local=sec*7.8666667-std::floor(sec*7.8666667);if(f>0){double ph=std::fmod(sec*f,1.0);v+=(ph<.34?1.f:-1.f)*.11f*float(1.0-local*.72);}float bf=bass[int(sec*3.933333)%8];double bp=std::fmod(sec*bf,1.0);v+=(float(4*std::abs(bp-.5)-1))*.12f;int beat=int(sec*3.933333);double bt=sec*3.933333-std::floor(sec*3.933333);if(beat%4==0&&bt<.04)v+=float((.04-bt)*10)*.07f;}out[i]=int16_t(clampf(v*a->volume,-.8f,.8f)*32767);a->t+=1.0/22050.0;}}
};

class Game {
public:
    SDL_Window*window=nullptr;SDL_Renderer*renderer=nullptr;SDL_Joystick*joy=nullptr;Audio audio;SDL_AudioDeviceID audioDevice=0;
    enum Screen{HOME,GARAGE,OPTIONS,LAN,MATCH}screen=HOME;int menu=0,garageRow=0,car=0,paint=0,cheer=0,optionRow=0,lanRow=0,ipPart=0,gravityMode=0;std::array<int,4>ip{192,168,1,100};int matchLength=90;bool paused=false,lanActive=false,isHost=false,lastMenu=false,editingIP=false;std::string localIP="FIND WIFI IP",profilePath,savedSettings;Netplay net;Match game;float accumulator=0;bool running=true;std::chrono::steady_clock::time_point last;Controls control{};bool lastConfirm=false,lastBack=false,lastUp=false,lastDown=false;std::array<char,8>cpuName{{'J','U','N','G','L','E',' ',' '}};
    std::string settingsString()const{return std::to_string(car)+" "+std::to_string(paint)+" "+std::to_string(cheer)+" "+std::to_string(matchLength)+" "+std::to_string(gravityMode)+" "+(audio.enabled?"1":"0")+" "+std::to_string(audio.volume);}
    void loadSettings(){if(profilePath.empty())return;std::ifstream f(profilePath);int music=1;if(f&&f>>car>>paint>>cheer>>matchLength>>gravityMode>>music>>audio.volume){car=std::max(0,std::min(int(brands.size())-1,car));paint=(paint%12+12)%12;cheer=(cheer%4+4)%4;if(matchLength!=60&&matchLength!=90&&matchLength!=120)matchLength=90;gravityMode=(gravityMode%3+3)%3;audio.enabled=music!=0;audio.volume=clampf(audio.volume,.03f,.3f);}savedSettings=settingsString();}
    void saveSettings(){if(profilePath.empty())return;std::string value=settingsString();if(value==savedSettings)return;std::ofstream f(profilePath,std::ios::trunc);if(f){f<<value<<"\n";savedSettings=value;}}
    bool init(){if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_JOYSTICK|SDL_INIT_GAMECONTROLLER)!=0)return false;char*pref=SDL_GetPrefPath("orangutan-games","orangutan-overdrive");if(pref){profilePath=std::string(pref)+"profile.cfg";SDL_free(pref);}loadSettings();SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"0");window=SDL_CreateWindow("Orangutan Overdrive",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,1024,768,SDL_WINDOW_SHOWN|SDL_WINDOW_FULLSCREEN_DESKTOP);if(!window)window=SDL_CreateWindow("Orangutan Overdrive",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,1024,768,0);if(!window)return false;renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);if(!renderer)renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED);if(!renderer)renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);if(!renderer)return false;SDL_RenderSetLogicalSize(renderer,SW,SH);if(SDL_NumJoysticks()>0)joy=SDL_JoystickOpen(0);SDL_AudioSpec want{},got{};want.freq=22050;want.format=AUDIO_S16SYS;want.channels=1;want.samples=512;want.callback=Audio::callback;want.userdata=&audio;audioDevice=SDL_OpenAudioDevice(nullptr,0,&want,&got,0);if(audioDevice)SDL_PauseAudioDevice(audioDevice,0);last=std::chrono::steady_clock::now();return true;}
    ~Game(){net.close();if(audioDevice)SDL_CloseAudioDevice(audioDevice);if(joy)SDL_JoystickClose(joy);if(renderer)SDL_DestroyRenderer(renderer);if(window)SDL_DestroyWindow(window);SDL_Quit();}
    void poll(){control={};SDL_Event e;const Uint8*k=SDL_GetKeyboardState(nullptr);control.left=k[SDL_SCANCODE_LEFT]||k[SDL_SCANCODE_A];control.right=k[SDL_SCANCODE_RIGHT]||k[SDL_SCANCODE_D];control.up=k[SDL_SCANCODE_UP]||k[SDL_SCANCODE_W];control.down=k[SDL_SCANCODE_DOWN]||k[SDL_SCANCODE_S];control.jump=k[SDL_SCANCODE_SPACE]||k[SDL_SCANCODE_J];control.boost=k[SDL_SCANCODE_LSHIFT]||k[SDL_SCANCODE_K];control.rollL=k[SDL_SCANCODE_Q];control.rollR=k[SDL_SCANCODE_E];control.confirm=k[SDL_SCANCODE_RETURN]||k[SDL_SCANCODE_Z];control.back=k[SDL_SCANCODE_BACKSPACE]||k[SDL_SCANCODE_X];control.menu=k[SDL_SCANCODE_ESCAPE];
        if(joy){Uint8 hat=SDL_JoystickGetHat(joy,0);control.left|=(hat&SDL_HAT_LEFT)!=0;control.right|=(hat&SDL_HAT_RIGHT)!=0;control.up|=(hat&SDL_HAT_UP)!=0;control.down|=(hat&SDL_HAT_DOWN)!=0;control.back|=SDL_JoystickGetButton(joy,0);control.confirm|=SDL_JoystickGetButton(joy,1);control.jump|=SDL_JoystickGetButton(joy,1);control.boost|=SDL_JoystickGetButton(joy,2);control.rollR|=SDL_JoystickGetButton(joy,3);control.rollL|=SDL_JoystickGetButton(joy,4);control.rollR|=SDL_JoystickGetButton(joy,5);control.menu|=SDL_JoystickGetButton(joy,7);if(SDL_JoystickGetButton(joy,8)&&SDL_JoystickGetButton(joy,6))running=false;}
        while(SDL_PollEvent(&e)){if(e.type==SDL_QUIT)running=false;if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_ESCAPE&&screen!=MATCH)control.back=true;}
    }
    void startMatch(bool lan,bool hostSide){screen=MATCH;lanActive=lan;isHost=hostSide;paused=false;game=Match{};game.seconds=float(matchLength);resetKickoff();if(lan){bool ok=hostSide?net.openHost():net.openJoin(ipString());if(hostSide)localIP=Netplay::localAddress();if(!ok){lanActive=false;screen=LAN;}}else net.close();}
    void resetKickoff(){game.f.ball={SW/2.f,210};game.f.bv={0,0};game.f.cars[0]={{145,303},{0,0},0,100,true,0};game.f.cars[1]={{367,303},{0,0},PI,100,true,1};game.history.clear();}
    std::string ipString()const{return std::to_string(ip[0])+"."+std::to_string(ip[1])+"."+std::to_string(ip[2])+"."+std::to_string(ip[3]);}
    NetInput cpu(){NetInput n;Player&p=game.f.cars[1];float dx=game.f.ball.x-p.p.x;n.drive=dx>10?1:(dx<-10?-1:0);n.jump=(game.f.ball.y<225&&std::abs(dx)<110&&p.grounded);n.boost=(dx<-130&&p.boost>25);return n;}
    float gravityScale()const{return gravityMode==1?.64f:(gravityMode==2?1.32f:1.f);}
    void updatePlayer(Player&p,const NetInput&c,float dt){int drive=c.drive;float dir=p.side==0?1.f:-1.f;if(p.grounded){p.v.x+=float(drive)*570.f*dt;p.v.x*=std::pow(.988f,dt*60.f);p.v.x=clampf(p.v.x,-250,250);if(c.jump&&p.grounded){p.v.y=-440;p.grounded=false;}if(c.boost&&p.boost>0){p.v.x+=dir*170*dt;p.boost-=22*dt;}}else{p.v.y+=GRAVITY*gravityScale()*dt;if(c.boost&&p.boost>0){float ax=std::cos(p.angle)*470.f,ay=std::sin(p.angle)*470.f;p.v.x+=ax*dt;p.v.y+=ay*dt;p.boost-=30*dt;}p.angle+=float(c.roll)*3.2f*dt;p.v.x=clampf(p.v.x,-390,390);}p.boost=clampf(p.boost+10*dt,0,100);p.p=p.p+p.v*dt;if(p.p.y>303){p.p.y=303;p.v.y=0;p.grounded=true;}if(p.p.y<105){p.p.y=105;p.v.y=std::max(0.f,p.v.y);}p.p.x=clampf(p.p.x,68,444);if((p.p.x<=69&&p.p.y>220)||(p.p.x>=443&&p.p.y>220)){p.v.x*=-.3f;}}
    void physics(float dt,const NetInput&c0,const NetInput&c1){for(int n=0;n<2;n++)updatePlayer(game.f.cars[n],n==0?c0:c1,dt);V&b=game.f.ball;V&v=game.f.bv;v.y+=GRAVITY*.78f*gravityScale()*dt;b=b+v*dt;v=v*std::pow(.999f,dt*60.f);
        if(b.y>328){b.y=328;v.y=-std::abs(v.y)*.74f;if(std::abs(v.y)<55)v.y=0;v.x*=.93f;}if(b.y<99){b.y=99;v.y=std::abs(v.y)*.76f;}
        if(b.x<41&&!(b.y>216&&b.y<292)){b.x=41;v.x=std::abs(v.x)*.82f;}if(b.x>471&&!(b.y>216&&b.y<292)){b.x=471;v.x=-std::abs(v.x)*.82f;}
        // Goal frame posts and crossbar.
        for(int side=0;side<2;side++){float gx=side?465.f:47.f;for(float gy:{213.f,295.f}){V d=b-V{gx,gy};if(length(d)<14){V nn=norm(d);b=V{gx,gy}+nn*14;float vn=v.x*nn.x+v.y*nn.y;if(vn<0)v=v-nn*(1.72f*vn);}}}
        for(int i=0;i<2;i++){Player&p=game.f.cars[i];V d=b-p.p;float reach=30;if(length(d)<reach){V nn=norm(d);b=p.p+nn*reach;float push=std::max(100.f,p.v.x*nn.x+p.v.y*nn.y);v=v+nn*(push+190);v.x=clampf(v.x,-510,510);v.y=clampf(v.y,-470,470);}}
        if(b.x<28&&b.y>216&&b.y<294){scoreGoal(1);return;}if(b.x>484&&b.y>216&&b.y<294){scoreGoal(0);return;}
        game.seconds-=dt;if(game.seconds<=0){game.seconds=0;if(game.score[0]==game.score[1])game.overtime=true;else game.phase=FINISHED;}if(game.overtime&&game.score[0]!=game.score[1])game.phase=FINISHED;
    }
    void scoreGoal(int scorer){game.score[scorer]++;game.clip=game.history;game.clip.push_back(game.f);if(game.clip.size()>110)game.clip.erase(game.clip.begin(),game.clip.end()-110);game.clipClock=0;game.phase=REPLAY;game.replayTime=0;}
    void finishReplay(){if(game.score[0]>=5||game.score[1]>=5||(game.overtime&&game.score[0]!=game.score[1]))game.phase=FINISHED;else{game.phase=PLAYING;resetKickoff();}}
    Frame remoteReplayFrame(){if(game.clip.empty())return game.f;size_t idx=std::min(game.clip.size()-1,size_t(game.clipClock*60));return game.clip[idx];}
    void tick(float dt){bool menuEdge=control.menu&&!lastMenu;lastMenu=control.menu;if(screen!=MATCH){lastConfirm=control.confirm;lastBack=control.back;lastUp=control.up;lastDown=control.down;return;}if(menuEdge&&!lanActive){if(paused){paused=false;}else paused=true;}if(paused){if(control.back){screen=HOME;paused=false;}return;}if(game.phase==FINISHED){if(control.confirm||control.back){if(lanActive){net.close();lanActive=false;}screen=HOME;game=Match{};}return;}
        if(lanActive){NetInput mine=Netplay::pack(control);net.pump(dt,mine,game);if(!isHost){if(net.haveState){Phase incoming=Phase(net.latest.phase);if(incoming==REPLAY&&game.phase!=REPLAY){game.clip=game.history;if(game.clip.size()>110)game.clip.erase(game.clip.begin(),game.clip.end()-110);game.clip.push_back(net.latest.f);game.clipClock=0;game.replayTime=0;}if(incoming==PLAYING&&game.phase==REPLAY){game.clip.clear();game.history.clear();}game.phase=incoming;game.score[0]=net.latest.s0;game.score[1]=net.latest.s1;game.seconds=net.latest.seconds;game.f=net.latest.f;if(game.phase==PLAYING){game.history.push_back(game.f);if(game.history.size()>120)game.history.erase(game.history.begin());}else if(game.phase==REPLAY){game.clipClock+=dt;game.replayTime+=dt;}}}else{
                if(!net.connected){sendHostSnapshot(dt);}else{NetInput enemy=net.remote;physics(dt,mine,enemy);recordHistory();if(game.phase==REPLAY){game.replayTime+=dt;game.clipClock=game.replayTime;if(game.replayTime>2.55f)finishReplay();}sendHostSnapshot(dt);}
            }}else{NetInput h=Netplay::pack(control),b=cpu();if(game.phase==PLAYING){physics(dt,h,b);recordHistory();}else if(game.phase==REPLAY){game.replayTime+=dt;game.clipClock=game.replayTime;if(game.replayTime>2.55f)finishReplay();}}
        if(control.back){if(lanActive){net.close();lanActive=false;}screen=HOME;}
    }
    void recordHistory(){if(game.phase!=PLAYING)return;game.history.push_back(game.f);if(game.history.size()>110)game.history.erase(game.history.begin());}
    float hostSend=0;void sendHostSnapshot(float dt){if(net.fd<0||!net.host)return;hostSend-=dt;if(hostSend>0)return;hostSend=.033f;WireState w;w.phase=game.phase;w.s0=uint8_t(game.score[0]);w.s1=uint8_t(game.score[1]);w.seconds=game.seconds;w.f=game.f;char buf[sizeof(WireState)+1];buf[0]=3;std::memcpy(buf+1,&w,sizeof(w));if(net.connected)sendto(net.fd,buf,sizeof(buf),0,reinterpret_cast<sockaddr*>(&net.peer),sizeof(net.peer));}

    void updateMenu(){bool confirm=control.confirm&&!lastConfirm,back=control.back&&!lastBack,up=control.up&&!lastUp,down=control.down&&!lastDown;lastConfirm=control.confirm;lastBack=control.back;lastUp=control.up;lastDown=control.down;
        if(screen==HOME){if(up)menu=(menu+3)%4;if(down)menu=(menu+1)%4;if(confirm){if(menu==0)startMatch(false,false);else if(menu==1){screen=GARAGE;garageRow=0;}else if(menu==2){screen=LAN;lanRow=0;editingIP=false;}else{screen=OPTIONS;optionRow=0;}}}
        else if(screen==GARAGE){if(back){screen=HOME;return;}if(up)garageRow=(garageRow+2)%3;if(down)garageRow=(garageRow+1)%3;int delta=int(control.right&&!lastRight)-int(control.left&&!lastLeft);if(delta){if(garageRow==0)car=(car+int(brands.size())+delta)%int(brands.size());else if(garageRow==1)paint=(paint+12+delta)%12;else cheer=(cheer+4+delta)%4;}}
        else if(screen==OPTIONS){if(back){screen=HOME;return;}if(up)optionRow=(optionRow+3)%4;if(down)optionRow=(optionRow+1)%4;int delta=int(control.right&&!lastRight)-int(control.left&&!lastLeft);if(delta){if(optionRow==0){const int choices[3]={60,90,120};int idx=matchLength==60?0:(matchLength==90?1:2);matchLength=choices[(idx+3+delta)%3];}else if(optionRow==1)audio.enabled=!audio.enabled;else if(optionRow==2)audio.volume=clampf(audio.volume+delta*.03f,.03f,.3f);else gravityMode=(gravityMode+3+delta)%3;}}
        else if(screen==LAN){if(back){screen=HOME;editingIP=false;return;}if(editingIP){if(up)ip[ipPart]=(ip[ipPart]+1)%256;if(down)ip[ipPart]=(ip[ipPart]+255)%256;if(control.left&&!lastLeft)ipPart=(ipPart+3)%4;if(control.right&&!lastRight)ipPart=(ipPart+1)%4;if(confirm)editingIP=false;}else{if(up)lanRow=(lanRow+3)%4;if(down)lanRow=(lanRow+1)%4;if(confirm){if(lanRow==0)startMatch(true,true);else if(lanRow==1)startMatch(true,false);else if(lanRow==2)editingIP=true;else screen=HOME;}}}
        lastRight=control.right;lastLeft=control.left;saveSettings();}
    bool lastRight=false,lastLeft=false;
    void frame(){auto frameStart=std::chrono::steady_clock::now();poll();auto now=frameStart;float dt=std::chrono::duration<float>(now-last).count();last=now;dt=clampf(dt,0,.05f);if(screen==MATCH){accumulator+=dt;while(accumulator>=1.f/60.f){tick(1.f/60.f);accumulator-=1.f/60.f;}}else updateMenu();draw();auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-frameStart).count();if(elapsed<16)SDL_Delay(Uint32(16-elapsed));}
    void drawBackground(bool arena){box(renderer,0,0,SW,SH,9,25,30);for(int y=0;y<SH;y+=8){uint8_t g=uint8_t(30+int(y*.08f));box(renderer,0,y,SW,8,8,g,32);} // distant canopy
        for(int i=0;i<28;i++){int x=(i*97+31)%SW,y=(i*43)%98;disk(renderer,x,y,20+(i%4)*5,uint8_t(15+i%3*5),uint8_t(66+i%4*8),uint8_t(45+i%3*4));line(renderer,x,y+8,x+int(std::sin(i)*24),y+38,45,94,58);}
        for(int i=0;i<12;i++){int x=(i*67+11)%SW;line(renderer,x,0,x+int(std::sin(i*3)*20),95,74,122,64);}
        if(arena){box(renderer,42,92,428,244,27,58,52);for(int i=0;i<7;i++){line(renderer,50+i*65,100,50+i*65,326,35,74,61);}for(int x=50;x<470;x+=16)box(renderer,x,327,9,5,67,128,74);box(renderer,0,337,SW,47,17,37,36);box(renderer,41,215,8,80,208,125,58);box(renderer,463,215,8,80,208,125,58);outline(renderer,41,215,14,80,255,199,108);outline(renderer,457,215,14,80,255,199,108);line(renderer,256,100,256,325,56,96,74);disk(renderer,256,211,31,56,92,67);disk(renderer,256,211,27,27,58,52);}
    }
    void drawCar(Player p,int body,int playerIndex,int style=0){auto rgb=paints[body%12];float angle=p.angle;int profile=style%6;float rear[6]={22,25,21,23,24,20},front[6]={25,27,23,22,24,22},roof[6]={9,8,10,12,8,12};V pts[8]={{-rear[profile],7},{-rear[profile]+1,-1},{-rear[profile]+5,-5},{-7,-roof[profile]},{8,-roof[profile]+1},{front[profile]-5,-4},{front[profile],1},{front[profile]-2,8}};std::vector<V> shape;for(V q:pts){V z=rotateLocal(q,angle);shape.push_back(p.p+z);}polygon(renderer,shape,rgb[0],rgb[1],rgb[2]);V hood=p.p+rotateLocal({float(front[profile]-8),-4},angle),nose=p.p+rotateLocal({front[profile],1},angle);line(renderer,int(hood.x),int(hood.y),int(nose.x),int(nose.y),255,229,156);V win[4]={{-7,-7},{7,-7},{12,-3},{-8,-3}};std::vector<V>w;for(V q:win)w.push_back(p.p+rotateLocal(q,angle));polygon(renderer,w,27,44,54);if(profile==2||profile==5){V sp0=p.p+rotateLocal({-rear[profile]+2,-7},angle),sp1=p.p+rotateLocal({-rear[profile]-4,-11},angle);line(renderer,int(sp0.x),int(sp0.y),int(sp1.x),int(sp1.y),231,222,170);line(renderer,int(sp1.x),int(sp1.y),int(sp1.x+6),int(sp1.y),231,222,170);}for(float x:{-14.f,14.f}){V ww=p.p+rotateLocal({x,9},angle);disk(renderer,int(ww.x),int(ww.y),4,9,17,18);disk(renderer,int(ww.x),int(ww.y),2,170,190,175);}if(p.boost>1){V tail=p.p+rotateLocal({-28,0},angle);line(renderer,int(tail.x),int(tail.y),int(tail.x-std::cos(angle)*9),int(tail.y-std::sin(angle)*9),255,176,76);}if(playerIndex==0){text(renderer,int(p.p.x)-3,int(p.p.y)-20,"P1",1,195,228,255);}else text(renderer,int(p.p.x)-3,int(p.p.y)-20,"P2",1,255,210,151);}
    void drawBall(V b){disk(renderer,int(b.x)+2,int(b.y)+3,12,7,21,20);disk(renderer,int(b.x),int(b.y),11,246,229,174);disk(renderer,int(b.x),int(b.y),7,197,111,48);disk(renderer,int(b.x)-3,int(b.y)-3,2,255,245,206);}
    void drawHud(){box(renderer,68,12,376,54,7,23,27);outline(renderer,68,12,376,54,88,138,93);box(renderer,76,18,120,42,44,94,70);box(renderer,316,18,120,42,72,65,51);text(renderer,99,25,std::to_string(game.score[0]),3,251,242,205);text(renderer,339,25,std::to_string(game.score[1]),3,251,242,205);std::string time=game.overtime?"OT":(std::to_string(int(game.seconds/60))+":"+(game.seconds<10?"0":"")+std::to_string(int(game.seconds)%60));text(renderer,220,24,time,2,255,224,126);text(renderer,82,73,"CANOPY CUP  /  FIRST TO 5",1,157,191,152);}
    void drawCelebration(){prevVx=256;prevVy=213;float wob=std::sin(game.replayTime*9.f)*5.f;int x=256,y=255+int(wob);disk(renderer,x,y+13,15,119,69,42);disk(renderer,x,y-5,14,151,90,53);disk(renderer,x-12,y-12,6,151,90,53);disk(renderer,x+12,y-12,6,151,90,53);disk(renderer,x-4,y-7,2,25,25,20);disk(renderer,x+4,y-7,2,25,25,20);line(renderer,x-5,y-1,x+5,y-1,37,28,20);if(cheer==0){line(renderer,x-10,y+5,x-22,y-12-int(wob),151,90,53);line(renderer,x+10,y+5,x+22,y-12+int(wob),151,90,53);disk(renderer,x-22,y-12-int(wob),4,151,90,53);disk(renderer,x+22,y-12+int(wob),4,151,90,53);}else if(cheer==1){for(int i=0;i<5;i++){int bx=x-28+i*14,by=y-18-(i%2)*12-int(wob);disk(renderer,bx,by,4,247,192,67);}}else if(cheer==2){for(int i=0;i<8;i++){int yy=215+i*7;int xx=256+int(std::sin(game.replayTime*3.f+i*.35f)*34);if(i)line(renderer,prevVx,prevVy,xx,yy,93,151,76);prevVx=xx;prevVy=yy;}line(renderer,x+7,y-3,x+16,y-16,151,90,53);}else{line(renderer,x-9,y+19,x-17,y+30,151,90,53);line(renderer,x+9,y+19,x+17,y+30,151,90,53);line(renderer,x-13,y+8,x-22,y-6-int(wob),151,90,53);line(renderer,x+13,y+8,x+22,y-6-int(wob),151,90,53);line(renderer,x-18,y-7,x-26,y-13,151,90,53);line(renderer,x+18,y-7,x+26,y-13,151,90,53);}}
    int prevVx=256,prevVy=160;
    void drawMatch(){drawBackground(true);if(game.phase==REPLAY&&!game.clip.empty()){Frame f=remoteReplayFrame();drawCar(f.cars[0],paint,0,car);drawCar(f.cars[1],(paint+5)%12,1,(car+7)%int(brands.size()));drawBall(f.ball);}else{drawCar(game.f.cars[0],paint,0,car);drawCar(game.f.cars[1],(paint+5)%12,1,(car+7)%int(brands.size()));drawBall(game.f.ball);}drawHud();text(renderer,88,357,"D-PAD DRIVE   A JUMP   Y BOOST   X/R1 TILT",1,142,181,150);if(game.phase==REPLAY){box(renderer,128,145,256,68,15,31,29);outline(renderer,128,145,256,68,243,185,78);text(renderer,190,157,"GOAL REPLAY",2,255,221,135);text(renderer,168,184,cheers[cheer],1,190,227,173);drawCelebration();}if(game.phase==FINISHED){box(renderer,107,136,298,102,12,28,29);outline(renderer,107,136,298,102,240,193,93);text(renderer,174,154,"MATCH OVER",2,255,225,154);text(renderer,135,185,"A TO RETURN TO JUNGLE",1);}if(paused){box(renderer,124,135,264,102,12,31,30);outline(renderer,124,135,264,102,104,165,103);text(renderer,205,153,"PAUSED",2);text(renderer,150,181,"START TO RESUME",1);text(renderer,144,198,"B TO LEAVE MATCH",1);}if(lanActive&&!net.connected){box(renderer,124,252,264,58,9,23,26);outline(renderer,124,252,264,58,85,143,93);text(renderer,146,261,isHost?"WAITING FOR DRIVER":"CONNECTING TO HOST",1,191,230,176);text(renderer,146,280,isHost?localIP:ipString(),2,255,220,143);}}
    void panel(int x,int y,int w,int h){box(renderer,x,y,w,h,10,29,31);outline(renderer,x,y,w,h,70,123,88);outline(renderer,x+3,y+3,w-6,h-6,34,71,59);}
    void drawHome(){drawBackground(false);for(int i=0;i<8;i++){int y=42+i*42;line(renderer,0,y,SW,y+int(std::sin(i)*9),18,51,42);} // jungle pattern
        panel(28,26,456,326);text(renderer,58,51,"ORANGUTAN",4,255,216,132);text(renderer,60,91,"OVERDRIVE",4,235,246,221);text(renderer,63,139,"CANOPY CUP  /  ARCADE CAR SOCCER",1,138,188,145);
        for(int i=0;i<4;i++){int yy=186+i*35;box(renderer,58,yy,212,28,menu==i?47:17,menu==i?101:46,menu==i?66:47);if(menu==i)box(renderer,58,yy,5,28,244,191,93);const char* labels[4]={"QUICK PLAY","GARAGE","LAN MATCH","OPTIONS"};text(renderer,75,yy+9,labels[i],1,menu==i?255:187,menu==i?228:207,menu==i?163:191);}
        drawCar(Player{{356,263},{0,0},-.2f,80,false,0},paint,0);disk(renderer,391,224,11,237,220,160);disk(renderer,374,208,6,38,71,47);disk(renderer,408,208,6,38,71,47);line(renderer,380,213,362,190,92,150,90);line(renderer,405,213,427,187,92,150,90);text(renderer,313,311,"JUNGLE BUILT. ROCKET DRIVEN.",1,162,205,159);text(renderer,296,333,"D-PAD MOVE   A SELECT   B BACK",1,144,178,155);
    }
    void drawGarage(){drawBackground(false);panel(28,24,456,336);text(renderer,52,43,"JUNGLE GARAGE",3,255,220,143);text(renderer,54,82,"PICK YOUR RIDE / PAINT / CELEBRATION",1,155,194,157);for(int i=0;i<3;i++){int yy=117+i*54;box(renderer,52,yy,408,43,garageRow==i?46:16,garageRow==i?94:43,garageRow==i?63:44);const char* lab=i==0?"CAR BODY":(i==1?"BODY PAINT":"GOAL CELEBRATION");text(renderer,64,yy+7,lab,1,176,214,179);if(i==0){text(renderer,64,yy+22,brands[car],1,255,228,165);drawCar(Player{{405.f,float(yy+22)},{0,0},0,0,false,0},paint,0,car);}else if(i==1){auto c=paints[paint];box(renderer,65,yy+22,23,13,c[0],c[1],c[2]);text(renderer,101,yy+23,"SWATCH "+std::to_string(paint+1)+" / 12",1,242,240,210);}else text(renderer,65,yy+23,cheers[cheer],1,242,240,210);}
        text(renderer,62,300,"18 RIDES   /   12 PAINTS   /   4 ORANGUTAN SHOWS",1,193,220,175);text(renderer,62,326,"UP/DOWN ROW   LEFT/RIGHT CHANGE   B BACK",1,145,180,157);}
    void drawOptions(){drawBackground(false);panel(34,28,444,326);text(renderer,62,45,"FIELD SETTINGS",3,255,220,143);const char*labels[4]={"MATCH LENGTH","RETRO GROOVE","MUSIC LEVEL","GRAVITY FIELD"};const char*gravityNames[3]={"JUNGLE 1.00X","MOON 0.64X","HEAVY 1.32X"};for(int i=0;i<4;i++){int yy=102+i*48;box(renderer,64,yy,384,39,optionRow==i?44:18,optionRow==i?91:45,optionRow==i?61:44);text(renderer,78,yy+5,labels[i],1,187,211,173);std::string value=i==0?std::to_string(matchLength)+" SECONDS":(i==1?(audio.enabled?"ON":"OFF"):(i==2?std::to_string(int(audio.volume*100))+" PERCENT":gravityNames[gravityMode]));text(renderer,78,yy+21,value,1,255,224,161);}text(renderer,74,321,"D-PAD TO TUNE   B BACK",1,157,194,161);}
    void drawLan(){drawBackground(false);panel(30,24,452,340);text(renderer,55,46,"LAN CANOPY",3,255,220,143);text(renderer,57,83,"SAME WI-FI  /  UDP 42816",1,164,203,166);const char*labels[4]={"HOST A MATCH","JOIN A MATCH","HOST IP ADDRESS","BACK TO JUNGLE"};for(int i=0;i<4;i++){int yy=118+i*43;box(renderer,57,yy,398,34,lanRow==i?45:18,lanRow==i?94:44,lanRow==i?60:43);text(renderer,69,yy+7,labels[i],1,lanRow==i?254:188,lanRow==i?228:206,lanRow==i?158:188);if(i==2){std::string s=ipString();text(renderer,290,yy+7,s,1,242,240,197);int bx=290;for(int j=0;j<ipPart;j++)bx+=textWidth(std::to_string(ip[j])+".",1);box(renderer,bx,yy+23,textWidth(std::to_string(ip[ipPart]),1),2,editingIP?255:180,editingIP?198:163,editingIP?92:139);if(editingIP)text(renderer,370,yy+8,"EDIT",1,255,198,92);}}text(renderer,61,304,"HOST: SHARE YOUR WIFI IP WITH A FRIEND",1,177,205,164);text(renderer,61,324,"A EDIT/DONE  LEFT/RIGHT OCTET  UP/DOWN VALUE",1,177,205,164);if(!net.error.empty())text(renderer,64,344,net.error,1,255,137,112);}
    void draw(){if(!renderer)return;if(screen==MATCH)drawMatch();else if(screen==HOME)drawHome();else if(screen==GARAGE)drawGarage();else if(screen==OPTIONS)drawOptions();else drawLan();SDL_RenderPresent(renderer);}
};
}

int main(int argc,char**argv){(void)argc;(void)argv;Game g;if(!g.init()){std::fprintf(stderr,"SDL init failed: %s\n",SDL_GetError());return 1;}while(g.running)g.frame();return 0;}
