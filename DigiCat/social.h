#pragma once
#include <stdint.h>
#include <math.h>

// Choreography in stage coordinates; no hardware or persistent state.
namespace social {
constexpr uint8_t First = 5, Last = 29;
inline bool isPair(uint8_t e) { return e >= First && e <= Last; }
inline uint32_t duration(uint8_t e) { return (e==13 || e==18 || e==19) ? 12000UL : isPair(e) ? 10000UL : 4200UL; }
inline const char* label(uint8_t e) {
  static const char* const text[] = {"", "A little bug!", "Watching fish...", "Oops! A toy fell", "Chasing a butterfly", "Nose boop!", "Follow the leader", "Taking turns grooming", "Sharing a toy", "Bird watching", "Watching fish", "Sneak & surprise", "High five!", "Nap together", "Chasing a butterfly", "A little kiss", "Cuddle time", "Licking ears", "Sulking, then friends", "Hide in a box", "Cushion buddies", "Cat tree time", "Window perch", "Bookshelf explorer", "Tail up hello", "Taking a sunny break", "Making biscuits", "Belly-up play", "Scratching post", "Slow blink together"};
  return e <= Last ? text[e] : "";
}
inline uint8_t pick(uint8_t previous, unsigned sample, bool quiet) {
  // Quiet scenes are chosen when tired, otherwise every scene is available.
  static const uint8_t calm[] = {5,7,9,10,13,15,16,17,19,20,24,25,26,29};
  uint8_t n = quiet ? sizeof(calm)/sizeof(calm[0]) : Last-First+1;
  uint8_t i = sample % n;
  uint8_t e = quiet ? calm[i] : uint8_t(First+i);
  if(e==previous) { i=(i+1)%n; e=quiet?calm[i]:uint8_t(First+i); }
  return e;
}
struct Scene { float a,b; int toyX,toyY; bool action; };
inline Scene scene(uint8_t e,uint32_t elapsed) {
  float t=elapsed*0.001f;
  // Keep the leader to the right of the partner. Never cross through each other.
  Scene s={156,78,120,0,elapsed>=2300 && elapsed<8000};
  switch(e) {
    case 5: case 7: case 12: case 15: case 16: case 17:
      if(elapsed<8000) { s.a=147;s.b=93; } break;
    case 6: { float c=116+26*sinf(t*1.35f); s.a=c+30;s.b=c-30;break; }
    case 8: { float c=116+23*sinf(t*1.4f);s.a=c+30;s.b=c-30;s.toyX=int(c);s.toyY=int(10+fabsf(sinf(t*4.4f))*22);break; }
    case 9: s.a=117;s.b=57;break;
    case 10: s.a=176;s.b=116;break;
    case 11: if(elapsed<3500){s.a=160;s.b=77;}else if(elapsed<8000){s.a=148;s.b=91;}break;
    case 13: if(elapsed<10000){s.a=151;s.b=89;} s.action=elapsed>=2600&&elapsed<10000;break;
    case 18: if(elapsed<3200){s.a=151;s.b=89;}else if(elapsed<6500){s.a=176;s.b=56;}else{s.a=146;s.b=94;} s.action=elapsed>=2300&&elapsed<10500;break;
    case 19: s.a=151;s.b=86;s.action=elapsed>=2600&&elapsed<10000;break;
    case 20: s.a=154;s.b=83;break;
    case 21: s.a=177;s.b=84;break;
    case 22: s.a=154;s.b=56;break;
    case 23: s.a=177;s.b=109;break;
    case 24: s.a=152;s.b=85;break;
    case 25: s.a=154;s.b=83;break;
    case 26: case 29: s.a=149;s.b=91;break;
    case 27: s.a=153;s.b=87;break;
    case 28: s.a=171;s.b=84;break;
    case 14: {float c=116+25*sinf(t*1.8f);s.a=c+30;s.b=c-30;s.toyX=int(c+8*sinf(t*3));s.toyY=int(88+13*sinf(t*2.7f));break;}
  }
  return s;
}
// Rise, settle on a real surface, then return to the floor. Coordinates match room drawing.
constexpr int WindowY=110, ShelfY=117, TreeY=121;
inline bool elevated(uint8_t e) {return e>=21&&e<=23;}
inline float smooth(float u){u=u<0?0:u>1?1:u;return u*u*(3-2*u);}
inline float perchLift(uint8_t e,uint32_t ms,int floor){
  if(!elevated(e))return 0;
  float h=floor-(e==21?TreeY:e==22?WindowY:ShelfY);
  if(ms<2400||ms>=9000)return 0;
  if(ms<3400){float u=(ms-2400)/1000.f;return h*smooth(u)+8*sinf(u*3.14159265f);}
  if(ms<7600)return h;
  float u=(ms-7600)/1400.f;return h*(1-smooth(u))+5*sinf(u*3.14159265f);
}
inline bool quiet(uint8_t e) {return e==5||e==7||e==9||e==10||e==13||e==15||e==16||e==17||e==19||e==20||e==24||e==25||e==26||e==29;}
inline bool needsArrival(uint8_t e) { return isPair(e) && e!=6 && e!=8 && e!=14; }
inline uint8_t furnitureNeeded(uint8_t e) { return (e==21||e==28)?2:e==23?1:0; }
inline bool eligible(uint8_t e,bool tired,uint8_t furniture,bool cushions) {
  return isPair(e) && (!tired||quiet(e)) && (!furnitureNeeded(e)||(furniture&furnitureNeeded(e))) && (e!=20||cushions);
}
inline uint32_t eventMask(uint8_t e){return isPair(e)?(uint32_t(1)<<(e-First)):0;}
inline uint8_t choose(uint32_t seen,uint8_t previous,unsigned sample,bool tired,uint8_t furniture,bool cushions) {
  uint8_t candidates[Last-First+1], n=0;
  // Prioritize the recently added actions and furniture in the first part of each round.
  const uint8_t priority[]={26,27,28,29,21,22,23,7,17};
  for(uint8_t e:priority) if(eligible(e,tired,furniture,cushions)&&!(seen&eventMask(e))&&e!=previous) candidates[n++]=e;
  if(!n) for(uint8_t e=First;e<=Last;++e) if(eligible(e,tired,furniture,cushions)&&!(seen&eventMask(e))&&e!=previous)candidates[n++]=e;
  return n?candidates[sample%n]:0;
}

}
