#include "art.h"

namespace {

// Maps cat-space coordinates (origin between the paws, 1 unit = 1 px for an adult) to the target
struct Painter {
  lgfx::LovyanGFX& g;
  int cx, fy;
  float s;

  int X(float dx) const { return cx + int(lroundf(dx * s)); }
  int Y(float dy) const { return fy + int(lroundf(dy * s)); }
  int R(float r) const { return max(1, int(lroundf(r * s))); }

  void ellipse(float x, float y, float rx, float ry, uint16_t c) { g.fillEllipse(X(x), Y(y), R(rx), R(ry), c); }
  void circle(float x, float y, float r, uint16_t c) { g.fillCircle(X(x), Y(y), R(r), c); }
  void tri(float x0, float y0, float x1, float y1, float x2, float y2, uint16_t c) {
    g.fillTriangle(X(x0), Y(y0), X(x1), Y(y1), X(x2), Y(y2), c);
  }
  void line(float x0, float y0, float x1, float y1, float w, uint16_t c) {
    g.drawWideLine(X(x0), Y(y0), X(x1), Y(y1), max(0.5f, w * s), c);
  }
  // Arc stroke; angles in degrees, 0 = right, clockwise
  void arc(float x, float y, float r, float w, float a0, float a1, uint16_t c) {
    int rr = R(r);
    g.fillArc(X(x), Y(y), rr, max(0, rr - max(1, int(w * s + 0.5f))), a0, a1, c);
  }
};

void drawEye(Painter& p, float ex, float ey, const CatPose& pose) {
  using E = CatPose::Eyes;
  const uint16_t eyeLine=(pose.coat==10 || pose.coat==5 || pose.coat==3)?rgb(180,170,170):pal::ink;
  switch (pose.eyes) {
    case E::Open:
    case E::Sad: {
      float lx = max(-1.0f, min(1.0f, pose.look * 0.33f));
      float ry = pose.eyes == E::Sad ? 7 : 9;
      if(pose.coat==10 && pose.eyes==E::Open) {
        // Tuxedo cat: sleepy, grumpy eyes, but still cute and readable on a tiny screen.
        const float px = ex + lx * 0.75f;
        p.ellipse(ex, ey + 1, 8, 4, rgb(224,196,146));
        p.ellipse(px, ey + 1, 2.6f, 3.1f, pal::ink);
        p.circle(px - 1, ey, 1, pal::white);
        // softer top lid / brow, less harsh than before
        p.line(ex - 7, ey - 4, ex + 7, ey - 3, 1.3f, pal::ink);
        // a subtle lower lid keeps the eye shape cleaner
        p.line(ex - 5, ey + 5, ex + 5, ey + 4, 0.8f, rgb(110,98,96));
        break;
      }
      p.ellipse(ex, ey, 7, ry, pose.coat == 4 || pose.coat == 6 ? pal::blue : pose.coat == 5 ? pal::yellow : pal::eye);
      p.ellipse(ex + lx, ey + 1, 4, ry - 2, pal::ink);
      p.circle(ex + lx - 1.5f, ey - 2.5f, 1.5f, pal::white);
      if (pose.eyes == E::Sad) {
        float dir = ex < 0 ? 1 : -1;  // brows slope down towards the outside
        p.line(ex - 7 * dir, ey - 10, ex + 6 * dir, ey - 13, 1.5f, pal::ink);
      }
      break;
    }
    case E::Closed:
      p.arc(ex, ey - 2, 7, 2.2f, 20, 160, eyeLine);   // ︶
      break;
    case E::Happy:
      p.arc(ex, ey + 4, 7, 2.2f, 200, 340, eyeLine);  // ^
      break;
  }
}

void drawMouth(Painter& p, float y, CatPose::Mouth m) {
  using M = CatPose::Mouth;
  switch (m) {
    case M::Smile:
      p.arc(-3.5f, y, 3.5f, 1.6f, 0, 180, pal::ink);
      p.arc(3.5f, y, 3.5f, 1.6f, 0, 180, pal::ink);
      break;
    case M::Neutral:
      p.line(-3, y + 2, 3, y + 2, 1.2f, pal::ink);
      break;
    case M::Frown:
      p.arc(0, y + 6, 4, 1.6f, 200, 340, pal::ink);
      break;
    case M::Open:
      p.ellipse(0, y + 3, 4, 4, pal::ink);
      p.ellipse(0, y + 5, 2.5f, 2, pal::pink);
      break;
  }
}

void drawWhiskers(Painter& p, float y, uint16_t c) {
  for (int side = -1; side <= 1; side += 2) {
    p.line(side * 18, y - 3, side * 42, y - 7, 0.8f, c);
    p.line(side * 18, y, side * 43, y + 1, 0.8f, c);
    p.line(side * 18, y + 3, side * 40, y + 9, 0.8f, c);
  }
}

void drawEars(Painter& p, float headY, uint16_t fur, uint16_t stripe, float twitch=0) {
  for (int side = -1; side <= 1; side += 2) {
    float t=side==1?twitch:0;
    p.tri(side * 31, headY - 6, side * 27+t, headY - 38+fabsf(t)*.5f, side * 7, headY - 24, fur);
    p.tri(side * 25, headY - 11, side * 24+t*.7f, headY - 31+fabsf(t)*.4f, side * 12, headY - 22, pal::pink);
    p.line(side * 27+t, headY - 38+fabsf(t)*.5f, side * 25+t*.8f, headY - 34+fabsf(t)*.5f, 1.5f, stripe);
  }
}

}  // namespace

// Side-on gait: a single silhouette with four alternating paws and a stable head.
static void drawSideWalk(lgfx::LovyanGFX& g,int cx,int fy,const CatPose& c) {
  Painter p{g,cx,fy,c.scale}; const int d=c.direction;
  const float phase=c.walkPhase;
  uint16_t paw=(c.coat==3||c.coat==7||c.coat==9||c.coat==10||c.coat==11)?pal::white:c.fur;
  for(int i=0;i<=14;i++) {float t=i/14.f; p.circle(-d*(23+22*t),-23-19*t+5*sinf(t*3+c.tail),5-2*t,i>10?c.stripe:c.fur);}
  for(int i=0;i<4;i++) {
    float q=phase+(i%2)*3.14159f+(i/2)*1.25f;
    float x=d*((i%2?19:-19)+7*sinf(q));float y=-5-6*max(0.f,cosf(q));
    p.line(d*(i%2?19:-19),-24,x,y,8,i<2?c.stripe:c.fur);p.ellipse(x,y,6,4,i<2?c.stripe:paw);
    if(i==1){p.ellipse(0,-25+c.breathe*.3f,33,18,c.fur);p.ellipse(d*4,-17,22,7,paw);}
  }
  for(int i=0;i<3;i++){if(c.coat==11)p.ellipse(-10+i*10,-30,4,3,c.stripe);else if(c.coat!=10&&c.coat!=5)p.line(-10+i*10,-40,-8+i*10,-32,2,c.stripe);}
  float hx=d*27,hy=-43+1.2f*sinf(phase*2);
  p.tri(hx-d*15,hy-8,hx-d*14,hy-30,hx+d*1,hy-16,c.fur);
  p.tri(hx+d*2,hy-11,hx+d*9,hy-30,hx+d*17,hy-8,c.fur);
  p.tri(hx+d*5,hy-14,hx+d*9,hy-25,hx+d*13,hy-13,pal::pink);
  p.ellipse(hx,hy,21,18,c.fur);
  if(c.coat==11)p.ellipse(hx-d*7,hy-7,6,5,c.stripe);
  if(c.coat==6)p.ellipse(hx+d*9,hy+2,12,12,c.stripe);
  p.ellipse(hx+d*13,hy+6,10,7,paw);
  drawEye(p,hx+d*7,hy-3,c);
  p.circle(hx+d*22,hy+3,2.5f,pal::pink);
  p.line(hx+d*14,hy+9,hx+d*29,hy+8,1,c.coat==10?pal::white:pal::ink);
}

static void drawBellyUp(lgfx::LovyanGFX& g,int cx,int fy,const CatPose& c) {
  Painter p{g,cx,fy,c.scale};
  float r=c.roll, sway=5*r*sinf(c.walkPhase);uint16_t paw=(c.coat==3||c.coat==7||c.coat==9||c.coat==10||c.coat==11)?pal::white:c.fur;
  p.ellipse(2,-19,36,19+c.breathe*.5f,c.fur);p.ellipse(5,-22,24,13,paw==c.fur?pal::belly:paw);
  for(int i=0;i<=12;i++){float t=i/12.f;p.circle(27+17*t,-12-5*sinf(t*3+c.tail),5-2*t,c.fur);}
  for(int i=0;i<4;i++){float x=-11+i*11+sway;float y=-30-6*r*sinf(c.walkPhase+i*1.4f);p.line(x,-22,x,y,7,c.fur);p.ellipse(x,y,5,6,paw);p.circle(x,y-1,2,pal::pink);}
  float hx=-18-11*r+sway*.4f,hy=-33+8*r;
  p.tri(hx-18,hy-5,hx-20,hy-25,hx-3,hy-15,c.fur);p.tri(hx+5,hy-13,hx+14,hy-25,hx+19,hy-4,c.fur);
  p.ellipse(hx,hy,22,17,c.fur);if(c.coat==10)p.ellipse(hx,hy+4,9,13,pal::white);if(c.coat==11)p.ellipse(hx-10,hy-5,5,5,c.stripe);
  CatPose happy=c;happy.eyes=CatPose::Eyes::Happy;drawEye(p,hx-9,hy-1,happy);drawEye(p,hx+9,hy-1,happy);
  p.tri(hx-3,hy+5,hx+3,hy+5,hx,hy+8,pal::pink);
  p.arc(hx,hy+10,4,1,0,180,pal::ink);
}

void drawCatSitting(lgfx::LovyanGFX& g, int cx, int floorY, const CatPose& pose) {
  if(pose.roll>.46f){drawBellyUp(g,cx,floorY,pose);return;}
  if(pose.roll>0.02f){CatPose transition=pose;transition.roll=0;transition.stretch=max(transition.stretch,pose.roll*1.65f);transition.headLean-=pose.roll*16;transition.nod+=pose.roll*8;transition.turn=0;drawCatSitting(g,cx,floorY,transition);return;}
  if(pose.turn>0.55f && pose.reach<0.05f && pose.groom<0.05f && pose.stretch<0.1f && fabsf(pose.knead)<.05f && pose.scratch<.05f){drawSideWalk(g,cx,floorY,pose);return;}
  Painter p{g, cx, floorY, pose.scale};
  const float b = pose.breathe;

  // Tail (behind the body): quadratic curve sweeping up, tip swaying
  {
    float x0 = 20, y0 = -8, x1 = 54, y1 = -12, x2 = 44 + pose.tail * 12, y2 = -58;
    const int n = 16;
    for (int i = 0; i <= n; i++) {
      float t = float(i) / n, u = 1 - t;
      float x = u * u * x0 + 2 * u * t * x1 + t * t * x2;
      float y = u * u * y0 + 2 * u * t * y1 + t * t * y2;
      p.circle(x, y, 6.0f - 2.0f * t, i > n - 4 ? pose.stripe : pose.fur);
    }
  }

  // Body
  p.ellipse(0, -24 + b * 0.5f + pose.stretch * 8, 28 + pose.stretch * 7, 24 + b * 0.5f - pose.stretch * 8, pose.fur);
  p.ellipse(0, -20 + pose.stretch * 7, 16 + pose.stretch * 3, 15 - pose.stretch * 5, (pose.coat == 3 || pose.coat == 7 || pose.coat == 9 || pose.coat == 10 || pose.coat == 11) ? pal::white : (pose.coat == 5 ? pose.fur : pal::belly));
  for (int side = -1; side <= 1; side += 2) {
    for (int i = 0; i < 3; i++) {
      float y = -36 + i * 9;
      if(pose.coat==11) p.ellipse(side*(20+i%2*3),y,4+i%2,3,pose.stripe);
      else if(pose.coat!=10) p.line(side * 27, y, side * 19, y + 2, 1.8f, pose.stripe);
    }
  }

  // Front paws
  for (int side = -1; side <= 1; side += 2) {
    float dy = -max(0.0f, side * pose.stride) * 6 - max(0.f,side*pose.knead)*9;
    float px = side * (11 + pose.stretch * 15);
    if(fabsf(pose.knead)>.02f) p.line(side*12,-18,px,-4+dy,9,pose.fur);
    p.ellipse(px, -4 + dy, 8 + pose.stretch * 4, 5, (pose.coat == 3 || pose.coat == 7 || pose.coat == 9 || pose.coat == 10 || pose.coat == 11) ? pal::white : (pose.coat == 6 ? pose.stripe : pose.fur));
    p.line(px, -6 + dy, px, -1 + dy, 0.8f, pose.stripe);
  }

  // Head
  p.cx=cx+int(lroundf(pose.headLean*pose.scale));
  const float hy = -60 + b * 0.3f + pose.stretch * 15 + pose.nod;
  if (pose.coat == 8) { // folded ears
    for (int side=-1; side<=1; side+=2) { p.ellipse(side*24,hy-20,11,9,pose.fur); p.ellipse(side*25,hy-19,6,4,pose.stripe); }
  } else drawEars(p, hy, pose.coat == 6 ? pose.stripe : pose.fur, pose.stripe, pose.ear);
  p.ellipse(0, hy, 33, 27, pose.fur);
  for (int side = -1; side <= 1; side += 2) {  // cheek fluff
    p.tri(side * 30, hy + 2, side * 39, hy + 9, side * 28, hy + 13, pose.fur);
  }
  if (pose.coat == 6) p.ellipse(0,hy+3,22,20,pose.stripe);
  if (pose.coat == 7) { p.ellipse(-17,hy-9,15,14,rgb(231,145,66)); p.ellipse(20,hy-10,12,13,rgb(74,65,68)); }
  if (pose.coat == 9) { p.ellipse(-22,hy+4,10,12,pal::white); p.ellipse(22,hy+4,10,12,pal::white); }
  if (pose.coat == 10) { p.ellipse(0,hy+2,12,24,pal::white); p.ellipse(0,hy+12,18,11,pal::white); }
  if (pose.coat == 11) { p.ellipse(-15,hy-10,8,7,pose.stripe); p.ellipse(17,hy-12,6,6,pose.stripe); p.ellipse(-20,hy+4,7,6,pose.stripe); p.ellipse(20,hy+2,6,5,pose.stripe); }
  if(pose.coat==11) {p.ellipse(-6,hy-20,4,4,pose.stripe);p.ellipse(7,hy-23,4,3,pose.stripe);}
  else if(pose.coat!=10) {
    p.line(-8, hy - 26, -6, hy - 18, 2, pose.stripe);
    p.line(0, hy - 27, 0, hy - 19, 2, pose.stripe);
    p.line(8, hy - 26, 6, hy - 18, 2, pose.stripe);
  }

  drawEye(p, -13, hy - 2, pose);
  drawEye(p, 13, hy - 2, pose);

  if (pose.blush) {
    p.ellipse(-22, hy + 8, 6, 3, pal::blush);
    p.ellipse(22, hy + 8, 6, 3, pal::blush);
  }

  if (pose.coat == 3 || pose.coat == 7 || pose.coat == 9 || pose.coat == 10 || pose.coat == 11) p.ellipse(0, hy + 10, 15, 9, pal::white);
  p.tri(-4, hy + 5, 4, hy + 5, 0, hy + 9, pal::pink);
  drawMouth(p, hy + 9, pose.coat==10 && pose.eyes==CatPose::Eyes::Open && pose.mouth==CatPose::Mouth::Smile ? CatPose::Mouth::Neutral : pose.mouth);
  drawWhiskers(p, hy + 8, pose.coat==10 ? rgb(225,216,205) : pal::ink);
  if(fabsf(pose.lick)>.1f) p.ellipse(pose.lick*8,hy+14,3+fabsf(pose.lick)*2,2.5f,pal::pink);
  p.cx=cx;
  if (pose.scratch > 0.01f) {
    const float w=pose.scratch, a=.5f+.5f*sinf(pose.walkPhase*2.3f);
    uint16_t paw=(pose.coat==3||pose.coat==7||pose.coat==9||pose.coat==10||pose.coat==11)?pal::white:pose.fur;
    for(int side=-1;side<=1;side+=2){float k=side==1?a:1-a;float x=side*11+(pose.scratchX-side*11)*w,y=-16+(pose.scratchBase+20*k/pose.scale+16)*w; p.line(side*11,-15,x,y,8,pose.fur);p.ellipse(x,y,6,4,paw);}
  } else if (pose.reach > 0.01f) {
    const float r = pose.reach;
    const int side = pose.reachSide;
    const float x = side*(15+25*r), y = -13-24*r;
    p.line(side*15,-16,x,y,9,pose.fur);
    p.ellipse(x,y,6,5,(pose.coat==3||pose.coat==7||pose.coat==9||pose.coat==10||pose.coat==11)?pal::white:pose.fur);
  }
  // Grooming: one paw repeatedly rises to the cheek, with a tiny tongue.
  if (pose.groom > 0.05f) {
    float py = -8 - 43 * pose.groom;
    const int side=pose.groomSide;
    p.line(side*17, -17, side*13, py, 10, pose.fur);
    p.ellipse(side*13, py, 8, 6, (pose.coat == 3 || pose.coat == 7 || pose.coat == 9 || pose.coat == 10 || pose.coat == 11) ? pal::white : (pose.coat == 6 ? pose.stripe : pose.fur));
    p.line(side*15, py - 3, side*15, py + 2, 0.8f, pose.stripe);
    if (pose.groom > 0.8f) p.ellipse(-5, hy + 15, 3, 4, pal::pink);
  }
}

void drawCatRear(lgfx::LovyanGFX& g, int cx, int floorY, const CatPose& pose, bool tomcat) {
  Painter p{g,cx,floorY,pose.scale};
  p.ellipse(0,-24,28,24,pose.fur);
  p.ellipse(-15,-5,12,6,pose.fur);p.ellipse(15,-5,12,6,pose.fur);
  const float hy=-60+pose.breathe*.3f;
  drawEars(p,hy,pose.fur,pose.stripe);
  p.ellipse(0,hy,33,27,pose.fur);
  // Back-facing head: no face or inner-ear highlights.
  for(int side=-1;side<=1;side+=2) p.tri(side*31,hy-6,side*27,hy-38,side*7,hy-24,pose.fur);
  if(pose.coat==10 || pose.coat==3) p.ellipse(0,-10,12,7,pal::white);
  else if(pose.coat==11) {p.ellipse(-15,-25,7,5,pose.stripe);p.ellipse(15,-31,6,5,pose.stripe);}
  else for(int side=-1;side<=1;side+=2) for(int i=0;i<3;++i) p.line(side*24,-35+i*9,side*16,-32+i*9,2,pose.stripe);
  if(tomcat) {p.ellipse(-3,-9,3,3,pose.stripe);p.ellipse(3,-9,3,3,pose.stripe);}
  // Tail lifts and gently bends away from the body.
  for(int i=0;i<=16;++i){float t=i/16.f; p.circle(24*t*t+pose.tail*9*t,-18-45*t,5-1.8f*t,i>12?pose.stripe:pose.fur);}
}

void drawCatSleeping(lgfx::LovyanGFX& g, int cx, int floorY, const CatPose& pose) {
  Painter p{g, cx, floorY, pose.scale};
  const float b = pose.breathe;

  // Curled body with stripes along the back
  p.ellipse(6, -18 - b * 0.5f, 42, 18 + b * 0.5f, pose.fur);
  for (int i = 0; i < 4; i++) {
    float x = -6 + i * 12;
    if(pose.coat==11) p.ellipse(x,-27-i%2*4,5,4,pose.stripe);
    else if(pose.coat!=10) p.line(x, -35 - b * 0.5f, x + 3, -27, 2, pose.stripe);
  }

  // Tail wrapped around the front
  for (int i = 0; i <= 14; i++) {
    float a = 0.15f + i * 0.19f;
    float x = 6 + 44 * cosf(a), y = -8 + 7 * sinf(a);
    p.circle(x, y, 5.5f, i < 3 ? pose.stripe : pose.fur);
  }

  // Head resting on the left
  const float hx = -28, hy = -24;
  for (int side = -1; side <= 1; side += 2) {
    float ex = hx + side * 12;
    if(pose.coat==8) { p.ellipse(ex,hy-15,8,6,pose.fur); p.ellipse(ex,hy-14,4,3,pose.stripe); }
    else { p.tri(ex - 9, hy - 10, ex + side * 2, hy - 30, ex + 9, hy - 12, pose.coat==6?pose.stripe:pose.fur);
    p.tri(ex - 5, hy - 12, ex + side * 2, hy - 24, ex + 5, hy - 13, pal::pink); }
  }
  p.ellipse(hx, hy, 24, 18, pose.fur);
  if (pose.coat == 6) p.ellipse(hx,hy+2,16,12,pose.stripe);
  if (pose.coat == 7) { p.ellipse(hx-11,hy-5,9,8,rgb(231,145,66)); p.ellipse(hx+13,hy-5,9,8,rgb(74,65,68)); }
  if (pose.coat == 10) { p.ellipse(hx,hy+1,10,15,pal::white); p.ellipse(hx,hy+8,15,8,pal::white); }
  if (pose.coat == 11) { p.ellipse(hx-9,hy-5,6,5,pose.stripe); p.ellipse(hx+11,hy-4,5,4,pose.stripe); p.ellipse(hx-14,hy+4,5,4,pose.stripe); }
  if (pose.coat == 3 || pose.coat == 9 || pose.coat == 10 || pose.coat == 11) p.ellipse(hx,hy+7,14,8,pal::white);
  p.arc(hx - 9, hy - 1, 5, 2, 20, 160, pose.coat==10?rgb(180,170,170):pal::ink);
  p.arc(hx + 9, hy - 1, 5, 2, 20, 160, pose.coat==10?rgb(180,170,170):pal::ink);
  p.tri(hx - 3, hy + 5, hx + 3, hy + 5, hx, hy + 8, pal::pink);
  if (pose.blush) {
    p.ellipse(hx - 16, hy + 7, 5, 2.5f, pal::blush);
    p.ellipse(hx + 16, hy + 7, 5, 2.5f, pal::blush);
  }
}

void drawHeart(lgfx::LovyanGFX& g, int x, int y, int r, uint16_t c) {
  int h = max(1, r / 2);
  g.fillCircle(x - h, y, h + 1, c);
  g.fillCircle(x + h, y, h + 1, c);
  g.fillTriangle(x - r - 1, y + 1, x + r + 1, y + 1, x, y + r + h, c);
}

void drawFish(lgfx::LovyanGFX& g, int x, int y, int r, uint16_t c) {
  g.fillEllipse(x - r / 4, y, r * 3 / 4, r / 2, c);
  g.fillTriangle(x + r / 3, y, x + r, y - r / 2, x + r, y + r / 2, c);
  g.fillCircle(x - r / 2, y - 1, max(1, r / 8), pal::white);
}

void drawBall(lgfx::LovyanGFX& g, int x, int y, int r, uint16_t c) {
  g.fillCircle(x, y, r, c);
  g.fillArc(x, y, r, 0, 290, 340, pal::white);  // beach-ball wedges
  g.fillArc(x, y, r, 0, 110, 160, pal::white);
}

void drawBolt(lgfx::LovyanGFX& g, int x, int y, int r, uint16_t c) {
  g.fillTriangle(x + r / 3, y - r, x - r / 2, y + r / 6, x + r / 8, y + r / 6, c);
  g.fillTriangle(x - r / 3, y + r, x + r / 2, y - r / 6, x - r / 8, y - r / 6, c);
}

void drawMoon(lgfx::LovyanGFX& g, int x, int y, int r, uint16_t c, uint16_t bg) {
  g.fillCircle(x, y, r, c);
  g.fillCircle(x + r / 2, y - r / 3, r - 1, bg);
}

void drawBowl(lgfx::LovyanGFX& g, int x, int floorY, int fill) {
  const uint16_t bowl = rgb(70, 130, 220), rim = rgb(120, 175, 245), kibble = rgb(170, 100, 50);
  for (int i = 0; i < fill * 2; i++) g.fillCircle(x - 9 + i * 18 / max(1, fill * 2 - 1), floorY - 12 - (i % 2) * 2, 3, kibble);
  g.fillEllipse(x, floorY - 6, 15, 7, bowl);
  g.fillRect(x - 15, floorY - 12, 31, 6, bowl);
  g.fillEllipse(x, floorY - 12, 15, 3, rim);
  if (fill > 0) g.fillEllipse(x, floorY - 13, 11, 2, kibble);
}
