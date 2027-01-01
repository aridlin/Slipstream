// Convert the artist's 4032x3024 sprites to a dedicated full-colour character palette.
// c++ -std=c++17 -O2 tooling/relia_atlas.cpp -lpng -o bake
// ./bake <folder-of-exports> <output.hpp> <proof-folder>
#include <png.h>
#include <algorithm>
#include <array>
#include <stdexcept>
#include <cmath>
#include <fstream>
#include <vector>
#include <cstdio>
#include <string>
using namespace std;
struct Pixel{unsigned char r,g,b,a;};
// Flat ink, face, scarlet and cyan are used by the one-pixel details.
// The following ramps retain the shirt, cherry, coral and pearl gradients.
constexpr Pixel inks[]={
 {0,0,0,0},{9,2,10,255},{255,236,237,255},{254,40,65,255},{158,255,255,255},
 {7,1,7,255},{32,7,16,255},{62,17,28,255},
 {115,10,33,255},{169,12,39,255},{202,15,51,255},{231,21,51,255},
 {250,39,66,255},{252,52,60,255},{255,65,40,255},{252,79,85,255},
 {255,103,101,255},{250,129,114,255},{255,151,134,255},
 {100,54,67,255},{145,81,91,255},{176,112,129,255},{226,134,155,255},
 {172,177,200,255},{205,189,207,255},{221,199,210,255},{245,177,191,255},
 {255,185,158,255},{254,205,209,255},{250,220,223,255},{246,235,238,255},{255,251,248,255}
};
constexpr unsigned short rgb555(Pixel p){
 return p.a?0x8000|((p.r>>3)<<10)|((p.g>>3)<<5)|(p.b>>3):0;
}
static_assert(std::size(inks)==32);
struct Image {
 int w,h;
 vector<Pixel> pixels;
 Image(const string& path,int width,int height):w(width),h(height),pixels(w*h){
  png_image im{};im.version=PNG_IMAGE_VERSION;
  if(!png_image_begin_read_from_file(&im,path.c_str())||int(im.width)!=w||int(im.height)!=h)
   throw runtime_error("Wrong sprite dimensions or unreadable file: "+path);
  im.format=PNG_FORMAT_RGBA;
  if(!png_image_finish_read(&im,nullptr,pixels.data(),0,nullptr))throw runtime_error(path);
  png_image_free(&im);
 }
 // Measure coverage, not hidden RGB. A line thinner than the output grid
 // can still carry the whole expression (especially the smile and hearts).
 int tone(double cx,double cy,double step)const{
  // Coverage and colour are independent. Dark outlines stay sharp next to
  // a pale face, and fully transparent colour bleed is never sampled.
  constexpr int samples=14,area=samples*samples;
  struct Swatch{
   int n=0,r=0,g=0,b=0;
   void add(Pixel p){++n;r+=p.r;g+=p.g;b+=p.b;}
   int match(int first,int last)const{
    int best=first;double error=1e12;
    for(int k=first;k<=last;k++){
     Pixel p=inks[k];
     double dr=double(r)/n-p.r,dg=double(g)/n-p.g,db=double(b)/n-p.b;
     double e=dr*dr+dg*dg+db*db;
     if(e<error){error=e;best=k;}
    }
    return best;
   }
  } shadow,red,skin;
  int shine=0;
  for(int j=0;j<samples;j++)for(int i=0;i<samples;i++){
   int x=int(floor(cx+((i+.5)/samples-.5)*step));
   int y=int(floor(cy+((j+.5)/samples-.5)*step));
   if(x<0||x>=w||y<0||y>=h)continue;
   auto p=pixels[y*w+x];if(p.a<153)continue;
   if(p.r<193&&p.b>212&&p.g>215)++shine;
   if(p.r<91&&p.g<80)shadow.add(p);
   else if(p.r-p.g>87&&p.g<158)red.add(p);
   else skin.add(p);
  }
  int n=shadow.n+red.n+skin.n;
  if(n<area*.40)return (shadow.n>area*.14&&shadow.n>.85*n&&cy<1100)?1:0;
  if(shine>area*.12)return 4;
  if(shadow.n>n*.35)return shadow.match(5,7);
  if(red.n>=skin.n)return red.match(8,18);
  return skin.match(19,31);
 }
};
// The new standing exports supply the silhouette in all fourteen cells.
// Two additional expressions use the earlier close-ups, registered by eye position.
constexpr const char* poses[]={
 "230353","230642","230739","230457","230353","230003","225926",
 "225838","225838","225615","225742","225445","225400","225232"};
constexpr const char* closeup(int id){
 return id==1?"/Untitled235_20261231213727.png":id==8?"/Untitled237_20261231220632.png":nullptr;
}
constexpr int sizePx=128;
using Plate=array<unsigned char,sizePx*sizePx>;
Plate bake(const Image& sprite,const Image* face,int id){
 Plate data{};
 for(int y=0;y<128;y++)for(int x=0;x<128;x++){
  constexpr double pitch=25.3;
  const double sx=1940+(x+.5-64)*pitch,sy=(y+.5-5)*pitch;
  int p=sprite.tone(sx,sy,pitch);
  if(face&&sy<1180)p=face->tone((sx-921)*1.78,(sy+23)*1.78,pitch*1.78);
  data[y*128+x]=p;
 }
 // Ink continuity along a one-pixel silhouette. Keep intentional empty space
 // inside the crook of the elbow and around the small reaction marks.
 Plate result=data;
 for(int y=1;y<127;y++)for(int x=1;x<127;x++){
  const int k=y*128+x;
  if(data[k])continue;
  if(data[k+1]>7||data[k-1]>7||data[k-128]>7||data[k+128]>7)result[k]=1;
 }
 // Hand-retain contours smaller than one atlas texel. Cyan catches
 // keep the gaze legible even when the head is tilted.
 auto stamp=[&](int u,int v,initializer_list<string> lines){
  for(const auto& row:lines){int x=u;for(char c:row){
   if(c!=' ')result[v*128+x]=c=='#'?1:c=='.'?2:c=='r'?3:c=='*'?4:c=='p'?17:c=='s'?24:c=='h'?15:0;
   ++x;
  }++v;}
 };
 if(id<=12){
  // The heart and horns are thin black strokes in the export.
  for(int y=3;y<=14;y++)fill_n(result.begin()+128*y+39,15,0);
  for(int y=3;y<7;y++)fill_n(result.begin()+128*y+54,4,0);
  stamp(46,8,{"------- ","------- ","----##- ","-##-#-#","#--#--#","#-----#","-#---#-","--###  "});
  stamp(53,7,{"-###--","-#.#--","-#.#--","-#..#-","-#..#-","-#..# ","#...# ","#...# "});
  stamp(79,11,{" ##--"," #.#-"," #.#-"," ###-","  ##-"});
  const bool left=id==2||id==3||id==4||id==9;
  const bool flat=id==7||id==8;
  if(!flat){
   stamp(left?59:id==1||id==10||id==12?61:62,32,{"*"});
   stamp(left?70:id==1||id==10||id==12?74:75,31,{"*"});
  }
  if(id==1||id==4||id==5){
   stamp(56,37,{"  ####### "," #rrrrrrr#","#rhhhhhrr#","#rhp#p#hr#","#rhp#p#hr#"," #rhp#phr#"," #rhhhhrr# ","  #rrrr#  ","   ####   "});
  }else if(id==3||id==10||id==11){
   stamp(61,37,{"..#####..",".#.....#.",".#######.","..#####..","...rrr...","........."});
  }else if(id==8||id==9)stamp(61,38,{"#.......#",".#######.","........."});
  else stamp(63,39,{"..#.."});
 }else{
  const bool tilt=id==13;
  for(int y=7;y<=13;y++)fill_n(result.begin()+128*y+41,13,0);
  stamp(47,8,{"--------","----##--","-##-#-#-","#--#--#-","#----#- ","-#--#-  ","--##-   "});
  stamp(85,15,{"---------","-##-##---","#--#--#--","#-----#--","-#---#---","--#-#----","---#-----","---------","---------","---------"});
  if(!tilt)stamp(85,22,{"----##-","-##-#-#","#--#--#","-#---#-","--###--"});
  stamp(63,32,{"*"});stamp(76,tilt?32:34,{"*"});stamp(66,tilt?39:40,{"#"});
 }
 // Keep a continuous hem, both ankle wraps and the contrasting shoe insets.
 stamp(56,79,{"###rrrrrrrrr##","rr##########rr","rrrrrr#rrrrrrr"});
 stamp(55,103,{"####rr#  #rr###r#","#ppp###  ###pppr#","#ppppp#  #ppppp##","#ppppp#  #pppp## ","#hhhhp#  #####   ","#######  #rrrr#  "});
 stamp(52,115,{"    #    "," rrrrr   "," rrrrr   "});
 return result;
}
int main(int argc,char** argv){
 if(argc!=4)return 1;
 ofstream out(argv[2]);
 out<<"#pragma once\n// Generated with tooling/relia_atlas.cpp. Each pair is count minus one and a palette index.\n";
 out<<"static constexpr unsigned short reliaPalette[]={";
 for(auto p:inks)out<<rgb555(p)<<",";
 out<<"};\n";
 out<<"static constexpr const char* reliaFrames[]={\n";
 Plate standing{},raised{};
 for(int i=0;i<14;i++){
  string name=string(argv[1])+"/Untitled238_20261231"+poses[i]+".png";
  Image body(name,4032,3024);
  const char* detail=closeup(i+1);
  Plate p;
  if(detail){
   Image face(string(argv[1])+detail,4032,3024);
   p=bake(body,&face,i+1);
  }else p=bake(body,nullptr,i+1);
  // Frames filmed straight-on share a silhouette. Hold the crown and curl
  // still as she speaks. Keep both angled heads and the emphatic lean intact.
  if(i>=2&&i<10)copy(standing.begin(),standing.begin()+27*128,p.begin());
  // Fix registration drift from the scale changes on the speaking frames.
  Plate& master=(i==0||i==3||i==4)?raised:standing;
  if(i==0||i==1)master=p;
  else copy(master.begin()+52*128,master.end(),p.begin()+52*128);
  if(i>0)copy(raised.begin()+96*128,raised.end(),p.begin()+96*128);
  string encoded;
  constexpr char digits[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz+/";
  for(unsigned k=0;k<p.size();){
   unsigned end=k+1;
   while(end<p.size()&&end-k<64&&p[end]==p[k])end++;
   encoded+=digits[end-k-1];encoded+=digits[p[k]];k=end;
  }
  out<<" // "<<i+1<<"  "<<poses[i]<<"\n";
  for(unsigned j=0;j<encoded.size();j+=100)out<<" \""<<encoded.substr(j,100)<<"\""<<(j+100>=encoded.size()?",":"")<<"\n";
  array<Pixel,128*128> proof{};
  for(int k=0;k<128*128;k++)proof[k]=inks[p[k]];
  png_image im{};im.version=PNG_IMAGE_VERSION;im.width=im.height=128;im.format=PNG_FORMAT_RGBA;
  string target=string(argv[3])+"/Aurelia-"+to_string(101+i).substr(1)+".png";
  if(!png_image_write_to_file(&im,target.c_str(),false,proof.data(),0,nullptr))return 2;
 }
 out<<"};\n";
 return out.good()?0:3;
}
