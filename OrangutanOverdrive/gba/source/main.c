#include <gba.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define W 240
#define H 160
#define PIX(x,y,c) vid_mem[(y)*W+(x)]=(c)
#define C(r,g,b) RGB15((r)>>3,(g)>>3,(b)>>3)

typedef struct { int x,y,vx,vy,angle,boost; } Car;
typedef struct { int x,y,vx,vy; } Ball;
typedef struct { int bx,by,c0x,c0y,c1x,c1y; } Ghost;
static const char *cars[18]={"FORD GT","PORSCHE 911","NISSAN GT-R","TOYOTA SUPRA","HONDA NSX","SUBARU WRX","MAZDA RX-7","CHEVY CORVETTE","DODGE VIPER","BMW M3","MERCEDES AMG GT","AUDI R8","LAMBORGHINI EVO","FERRARI 488","MCLAREN 720S","VW GOLF GTI","LOTUS EVIJA","ASTON MARTIN"};
static const char *cheers[4]={"ORANGUTAN FLEX","BANANA BURST","VINE SWING","CANOPY BOUNCE"};
static const u16 paint[12]={0x3D4F,0x1F2F,0x55CF,0x6C1F,0x7E9F,0x7F0D,0x42B5,0x7FFF,0x5EF7,0x2108,0x3EFF,0x2D6B};
static int screen=0,menu=0,row=0,carPick=0,paintPick=0,cheerPick=0,seconds=90,matchLength=90,gravity=0,music=1,score0=0,score1=0,phase=0,paused=0,clockFrames=0,replayPos=0,replayLen=0,frameCount=0;
static Car p0,p1; static Ball ball; static Ghost replay[64]; static int replayHead=0;

static void pixel(int x,int y,u16 c){if((unsigned)x<W&&(unsigned)y<H)PIX(x,y,c);}
static void rect(int x,int y,int w,int h,u16 c){if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}if(x+w>W)w=W-x;if(y+h>H)h=H-y;for(int j=0;j<h;j++)for(int i=0;i<w;i++)PIX(x+i,y+j,c);}
static void outline(int x,int y,int w,int h,u16 c){rect(x,y,w,1,c);rect(x,y+h-1,w,1,c);rect(x,y,1,h,c);rect(x+w-1,y,1,h,c);}
static void disk(int cx,int cy,int r,u16 c){for(int y=-r;y<=r;y++){int q=r*r-y*y;for(int x=-r;x<=r;x++)if(x*x<=q)pixel(cx+x,cy+y,c);}}
static const uint8_t *font(char c){
    static const uint8_t blank[5]={0,0,0,0,0};
    static const uint8_t f[42][5]={
      {14,17,31,17,17},{30,17,30,17,30},{15,16,16,16,15},{30,17,17,17,30},{31,16,30,16,31},{31,16,30,16,16},
      {15,16,23,17,15},{17,17,31,17,17},{14,4,4,4,14},{7,2,2,18,12},{17,18,28,18,17},{16,16,16,16,31},
      {17,27,21,17,17},{17,25,21,19,17},{14,17,17,17,14},{30,17,30,16,16},{14,17,21,18,13},{30,17,30,18,17},
      {15,16,14,1,30},{31,4,4,4,4},{17,17,17,17,14},{17,17,17,10,4},{17,17,21,21,10},{17,10,4,10,17},
      {17,10,4,4,4},{31,2,4,8,31},{14,17,19,21,14},{4,12,4,4,14},{30,1,14,16,31},{30,1,14,1,30},
      {18,18,31,2,2},{31,16,30,1,30},{14,16,30,17,14},{31,1,2,4,8},{14,17,14,17,14},{14,17,15,1,14},
      {0,4,0,4,0},{0,0,31,0,0},{0,0,0,0,4},{0,0,0,0,0},{0,0,0,0,0},{0,0,0,0,0}};
    if(c>='A'&&c<='Z')return f[c-'A'];if(c>='0'&&c<='9')return f[26+c-'0'];if(c==':')return f[36];if(c=='-')return f[37];if(c=='.')return f[38];return blank;
}
static void text(int x,int y,const char*s,u16 c,int scale){for(;*s;s++){char ch=*s;if(ch>='a'&&ch<='z')ch-=32;const uint8_t*g=font(ch);for(int yy=0;yy<5;yy++)for(int xx=0;xx<5;xx++)if(g[yy]&(1<<(4-xx)))rect(x+xx*scale,y+yy*scale,scale,scale,c);x+=6*scale;}}
static void background(void){rect(0,0,W,H,C(8,25,30));for(int i=0;i<18;i++){int x=(i*43+17)%W,y=(i*29)%62;disk(x,y,7+(i%4),C(22+i%3*4,68+i%4*5,44));rect(x-1,y+4,2,24,C(46,93,57));}for(int x=8;x<W;x+=27){rect(x,0,1,80,C(26,54,42));}}
static void drawCar(Car c,u16 color,int style){int half=style%3;rect(c.x-13,c.y-4,26,9,color);rect(c.x-7-half,c.y-8,14+half*2,5,color);rect(c.x-3,c.y-7,7,3,C(24,48,54));disk(c.x-8,c.y+5,3,C(2,8,10));disk(c.x+8,c.y+5,3,C(2,8,10));rect(c.x+10,c.y-3,3,2,C(255,231,156));if(c.boost>20)rect(c.x-19,c.y-1,5,2,C(255,162,62));}
static void drawBall(Ball b){disk(b.x+1,b.y+2,6,C(3,13,14));disk(b.x,b.y,5,C(255,235,180));disk(b.x,b.y,2,C(181,102,44));}
static void field(void){background();rect(18,30,204,110,C(24,58,52));outline(18,30,204,110,C(95,145,91));rect(18,91,5,32,C(245,190,85));rect(217,91,5,32,C(245,190,85));for(int x=22;x<220;x+=12)rect(x,136,7,4,C(79,133,81));outline(104,52,32,57,C(68,116,77));}
static void hud(void){char s[12];rect(45,5,150,21,C(9,24,27));outline(45,5,150,21,C(88,137,95));text(60,10,"P1",C(250,227,160),2);snprintf(s,sizeof(s),"%d",score0);text(82,9,s,C(255,255,225),3);text(113,10,"P2",C(250,227,160),2);snprintf(s,sizeof(s),"%d",score1);text(134,9,s,C(255,255,225),3);snprintf(s,sizeof(s),"%d:%02d",seconds/60,seconds%60);text(158,11,s,C(255,223,134),1);}
static void drawOrangutan(int x,int y,int mode){disk(x,y,9,C(156,91,52));disk(x,y-9,8,C(186,112,61));disk(x-7,y-12,3,C(186,112,61));disk(x+7,y-12,3,C(186,112,61));pixel(x-2,y-10,C(8,12,10));pixel(x+2,y-10,C(8,12,10));if(mode==0){rect(x-17,y-20,4,11,C(186,112,61));rect(x+13,y-20,4,11,C(186,112,61));}else if(mode==1){disk(x-15,y-15,3,C(255,210,64));disk(x+15,y-13,3,C(255,210,64));}else{rect(x-14,y-17,3,10,C(186,112,61));rect(x+11,y-17,3,10,C(186,112,61));}}
static void startGame(void){screen=3;score0=score1=clockFrames=0;seconds=matchLength;phase=0;ball=(Ball){120,82,0,0};p0=(Car){70,135,0,0,0,100};p1=(Car){170,135,0,0,0,100};replayHead=0;}
static void goal(int side){if(side==0)score0++;else score1++;replayLen=replayHead<64?replayHead:64;replayPos=0;phase=1;}
static void playTone(int hz){if(!music)return;REG_SOUNDCNT_X=0x80;REG_SOUNDCNT_L=0x1177;REG_SOUNDCNT_H=0x0002;REG_SOUND1CNT_L=0x0080;REG_SOUND1CNT_H=0xF080;REG_SOUND1CNT_X=(u16)(0x8000|(2048-131072/hz));}
static void gameStep(u16 held){if(phase==1){replayPos++;if(replayPos>100){phase=(score0>=5||score1>=5)?2:0;ball=(Ball){120,82,0,0};p0=(Car){70,135,0,0,0,100};p1=(Car){170,135,0,0,0,100};replayHead=0;}return;}if(phase==2)return;
    int d=(held&KEY_RIGHT?1:0)-(held&KEY_LEFT?1:0);p0.vx+=d*2;p0.vx=p0.vx*7/8;p0.x+=p0.vx/2;if(p0.x<37)p0.x=37;if(p0.x>203)p0.x=203;
    if((held&KEY_A)&&p0.y>=133)p0.vy=-8;if(held&KEY_B){p0.vx+=2;p0.boost-=1;if(p0.boost<0)p0.boost=0;}if(p0.y<133){p0.vy+=gravity==1?1:2;p0.y+=p0.vy/2;if(p0.y>133){p0.y=133;p0.vy=0;}}
    int dx=ball.x-p1.x;p1.vx+=dx>3?1:(dx<-3?-1:0);p1.vx=p1.vx*7/8;p1.x+=p1.vx/2;if(p1.x<37)p1.x=37;if(p1.x>203)p1.x=203;if(ball.y<88&&p1.y>=133)p1.vy=-7;if(p1.y<133){p1.vy+=gravity==1?1:2;p1.y+=p1.vy/2;if(p1.y>133){p1.y=133;p1.vy=0;}}
    ball.vy+=gravity==1?1:2;ball.x+=ball.vx;ball.y+=ball.vy;if(ball.y>132){ball.y=132;ball.vy=-ball.vy*3/4;}if(ball.y<34){ball.y=34;ball.vy=-ball.vy;}if(ball.x<23&&!(ball.y>92&&ball.y<122)){ball.x=23;ball.vx=-ball.vx;}if(ball.x>217&&!(ball.y>92&&ball.y<122)){ball.x=217;ball.vx=-ball.vx;}
    if((ball.x-p0.x)*(ball.x-p0.x)+(ball.y-p0.y)*(ball.y-p0.y)<300){ball.vx=4;ball.vy=-4;}if((ball.x-p1.x)*(ball.x-p1.x)+(ball.y-p1.y)*(ball.y-p1.y)<300){ball.vx=-4;ball.vy=-4;}
    replay[replayHead%64]=(Ghost){ball.x,ball.y,p0.x,p0.y,p1.x,p1.y};replayHead++;if(ball.x<18&&ball.y>92&&ball.y<122){goal(1);return;}if(ball.x>222&&ball.y>92&&ball.y<122){goal(0);return;}
    if(++clockFrames>=60){clockFrames=0;if(seconds>0)seconds--;else phase=2;}if(score0>=5||score1>=5)phase=2;
}
static void drawGame(void){field();hud();if(phase==1&&replayLen){int i=(replayHead-replayLen+replayPos/2+64)%64;drawCar((Car){replay[i].c0x,replay[i].c0y,0,0,0,0},paint[paintPick],carPick);drawCar((Car){replay[i].c1x,replay[i].c1y,0,0,0,0},paint[(paintPick+5)%12],carPick+4);drawBall((Ball){replay[i].bx,replay[i].by,0,0});}else{drawCar(p0,paint[paintPick],carPick);drawCar(p1,paint[(paintPick+5)%12],carPick+4);drawBall(ball);}if(phase==1){rect(65,53,110,30,C(10,31,30));outline(65,53,110,30,C(250,193,93));text(84,59,"GOAL REPLAY",C(255,225,155),2);drawOrangutan(120,108,cheerPick);}if(phase==2){rect(54,62,132,34,C(10,31,30));outline(54,62,132,34,C(250,193,93));text(75,70,"MATCH OVER",C(255,225,155),2);}if(paused){rect(73,59,94,30,C(9,28,29));outline(73,59,94,30,C(128,181,113));text(95,68,"PAUSED",C(255,225,155),2);}}
static void drawMenu(void){background();rect(15,12,210,136,C(10,29,31));outline(15,12,210,136,C(81,133,91));text(34,23,"ORANGUTAN",C(255,217,135),3);text(35,42,"OVERDRIVE",C(245,247,224),3);if(screen==0){const char*items[3]={"QUICK PLAY","GARAGE","OPTIONS"};for(int i=0;i<3;i++){int y=66+i*20;rect(32,y,112,16,menu==i?C(53,106,70):C(19,45,44));text(39,y+5,items[i],C(250,232,186),2);}drawOrangutan(181,104,0);text(157,126,"JUNGLE CUP",C(160,209,163),1);}else if(screen==1){text(31,63,"JUNGLE GARAGE",C(255,220,145),2);text(31,79,cars[carPick],C(246,246,222),2);drawCar((Car){177,86,0,0,0,0},paint[paintPick],carPick);text(31,102,"PAINT",C(171,216,173),2);rect(76,100,16,10,paint[paintPick]);text(31,118,cheers[cheerPick],C(242,226,166),1);text(31,135,"UP DOWN ROW  LEFT RIGHT",C(154,191,157),1);}else{text(31,65,"MATCH TIME",C(180,219,180),2);text(31,81,matchLength==90?"90 SECONDS":"120 SECONDS",C(247,228,172),2);text(31,100,"GRAVITY",C(180,219,180),2);text(31,116,gravity==1?"MOON":"JUNGLE",C(247,228,172),2);text(31,135,"A CHANGE  B BACK",C(154,191,157),1);}}
int main(void){irqInit();irqEnable(IRQ_VBLANK);REG_DISPCNT=MODE_3|BG2_ENABLE;for(;;){VBlankIntrWait();scanKeys();u16 held=keysHeld(),down=keysDown();if(screen==3){if(down&KEY_START)paused=!paused;if(!paused){gameStep(held);if(phase==2&&(down&(KEY_A|KEY_B)))screen=0;}drawGame();}else{if(screen==0){if(down&KEY_UP)menu=(menu+2)%3;if(down&KEY_DOWN)menu=(menu+1)%3;if(down&KEY_A){if(menu==0)startGame();else{screen=menu;row=0;}}if(down&KEY_B)screen=0;drawMenu();}else if(screen==1){if(down&KEY_B)screen=0;if(down&KEY_UP)row=(row+2)%3;if(down&KEY_DOWN)row=(row+1)%3;if(down&KEY_LEFT){if(row==0)carPick=(carPick+17)%18;else if(row==1)paintPick=(paintPick+11)%12;else cheerPick=(cheerPick+3)%4;}if(down&KEY_RIGHT){if(row==0)carPick=(carPick+1)%18;else if(row==1)paintPick=(paintPick+1)%12;else cheerPick=(cheerPick+1)%4;}drawMenu();}else{if(down&KEY_B)screen=0;if(down&KEY_UP)row=(row+2)%3;if(down&KEY_DOWN)row=(row+1)%3;if((down&KEY_LEFT)||(down&KEY_RIGHT)){if(row==0)matchLength=matchLength==90?120:90;else if(row==1)gravity=(gravity+1)%2;else music=!music;}if(down&KEY_A){if(row==0)matchLength=matchLength==90?120:90;else if(row==1)gravity=(gravity+1)%2;else music=!music;}drawMenu();}}if((frameCount++&15)==0)playTone(440+(frameCount%4)*80);}}
