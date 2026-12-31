// Convert the artist's 4032x3024 sprites to Rookfall's three inks.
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
  int n=0,dark=0,accent=0,light=0,shine=0;
  constexpr int samples=14,area=samples*samples;
  for(int j=0;j<samples;j++)for(int i=0;i<samples;i++){
   int x=int(floor(cx+((i+.5)/samples-.5)*step));
   int y=int(floor(cy+((j+.5)/samples-.5)*step));
   if(x<0||x>=w||y<0||y>=h)continue;
   auto p=pixels[y*w+x];if(p.a<153)continue;
   ++n;
   if(p.r<193&&p.b>212&&p.g>215)++shine;
   if(p.r<91&&p.g<80)++dark;
   else if(p.r-p.g>87&&p.g<158)++accent;
   else ++light;
  }
  if(n<area*.40)return (dark>area*.14&&dark>.85*n&&cy<1100)?1:0;
  if(shine>area*.12)return 2;
  if(dark>n*.35)return 1;
  return accent>=light?3:2;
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
  if((data[k+1]>1||data[k-1]>1||data[k-128]>1||data[k+128]>1))result[k]=1;
 }
 // Hand-retain contours smaller than one atlas texel. Dots of paper in
 // the eyes replace the artist's cyan catchlights in a three-ink theme.
 auto stamp=[&](int u,int v,initializer_list<string> lines){
  for(const auto& row:lines){int x=u;for(char c:row){
   if(c!=' ')result[v*128+x]=c=='#'?1:c=='.'?2:c=='r'?3:0;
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
   stamp(left?59:id==1||id==10||id==12?61:62,32,{"."});
   stamp(left?70:id==1||id==10||id==12?74:75,31,{"."});
  }
  if(id==1||id==4||id==5){
   stamp(56,37,{"  ####### "," #rrrrrrr#","#rrrrrrrr#","#rrr#r#rr#","#rrr#r#rr#"," #rrr#rrr#"," #rrrrrr# ","  #rrrr#  ","   ####   "});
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
  stamp(63,32,{"."});stamp(76,tilt?32:34,{"."});stamp(66,tilt?39:40,{"#"});
 }
 // Keep a continuous hem, both ankle wraps and the contrasting shoe insets.
 stamp(56,79,{"###rrrrrrrrr##","rr##########rr","rrrrrr#rrrrrrr"});
 stamp(55,103,{"####rr#  #rr###r#","#...###  ###...r#","#.....#  #.....##","#.....#  #....## ","#.....#  #####   ","#######  #rrrr#  "});
 stamp(52,115,{"    #    "," rrrrr   "," rrrrr   "});
 return result;
}
int main(int argc,char** argv){
 if(argc!=4)return 1;
 ofstream out(argv[2]);
 out<<"#pragma once\n// Generated with tooling/relia_atlas.cpp. Runs encode 1 to 16 texels and 2 bits of ink.\n";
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
   while(end<p.size()&&end-k<16&&p[end]==p[k])end++;
   encoded+=digits[(end-k-1)*4+p[k]];k=end;
  }
  out<<" // "<<i+1<<"  "<<poses[i]<<"\n";
  for(unsigned j=0;j<encoded.size();j+=100)out<<" \""<<encoded.substr(j,100)<<"\""<<(j+100>=encoded.size()?",":"")<<"\n";
  Pixel inks[]={{0,0,0,0},{16,9,16,255},{255,245,232,255},{242,41,67,255}};
  array<Pixel,128*128> proof{};
  for(int k=0;k<128*128;k++)proof[k]=inks[p[k]];
  png_image im{};im.version=PNG_IMAGE_VERSION;im.width=im.height=128;im.format=PNG_FORMAT_RGBA;
  string target=string(argv[3])+"/Aurelia-"+to_string(101+i).substr(1)+".png";
  if(!png_image_write_to_file(&im,target.c_str(),false,proof.data(),0,nullptr))return 2;
 }
 out<<"};\n";
 return out.good()?0:3;
}
