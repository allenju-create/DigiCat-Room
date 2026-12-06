#include "ui.h"
#include "art.h"
#include "config.h"
#include <Preferences.h>
#include "room_clock.h"
#include "social.h"

namespace {

// 240 x 320 portrait layout
constexpr int W = 240;
constexpr int HEADER_H = 34;
constexpr int STATS_Y = 35;
constexpr int STAGE_Y = 80;
constexpr int STAGE_H = 182;
constexpr int BTN_Y = 268;
constexpr int BTN_H = 46;
constexpr int BTN_W = 72;
constexpr int BTN_X[3] = {6, 84, 162};

constexpr int CAT_X = 120;
constexpr int CAT_MIN = 56, CAT_MAX = 177;
constexpr int COAT_X = 188, COAT_Y = 6, COAT_W = 46, COAT_H = 24;
constexpr uint16_t COAT_FUR[] = {pal::furOk, rgb(170,185,200), rgb(242,213,169), rgb(75,78,91), rgb(248,245,238), rgb(53,48,60), rgb(231,211,182), rgb(250,240,220), rgb(151,165,185), rgb(148,112,80), rgb(41,36,43), rgb(216,211,210)};
constexpr uint16_t COAT_STRIPE[] = {pal::stripeOk, rgb(95,112,135), rgb(186,145,104), rgb(45,48,61), rgb(220,221,225), rgb(43,39,49), rgb(91,66,63), rgb(220,211,193), rgb(112,129,155), rgb(79,59,46), rgb(24,22,27), rgb(156,146,148)};
constexpr uint8_t COAT_COUNT = sizeof(COAT_FUR)/sizeof(COAT_FUR[0]);
const char* COAT_NAME[] = {"Orange tabby","Silver tabby","Cream","Tuxedo","White","Black","Siamese","Calico","Blue Fold","Brown tabby","Grumpy tuxedo","Silver spots"};
constexpr uint8_t THEME_COUNT = 3;
constexpr int THEME_X = 77, THEME_W = 52, GAME_X = 133, GAME_W = 51;
constexpr uint32_t GAME_MS = 20000, MOUSE_MS = 1800;
constexpr uint8_t GAME_GOAL = 3;
constexpr uint16_t THEME_WALL[] = {rgb(198,228,250),rgb(250,218,225),rgb(199,230,200)};
constexpr uint16_t THEME_FLOOR[] = {rgb(236,214,182),rgb(239,211,201),rgb(225,215,184)};
constexpr uint16_t THEME_RUG[] = {rgb(220,145,155),rgb(177,148,220),rgb(111,172,150)};
constexpr int FLOOR_Y = STAGE_H - 14;  // inside the stage sprite

constexpr uint16_t BG        = pal::paper;
constexpr uint16_t HEADER_BG = rgb(62, 52, 84);
constexpr uint16_t BAR_BG    = rgb(230, 222, 210);
constexpr uint16_t WALL_DAY  = rgb(198, 228, 250);
constexpr uint16_t FLOOR_DAY = rgb(236, 214, 182);
constexpr uint16_t WALL_NIGHT  = rgb(38, 42, 86);
constexpr uint16_t FLOOR_NIGHT = rgb(66, 58, 92);

constexpr uint16_t BTN_COLOR[3] = {rgb(250, 190, 70), rgb(110, 200, 120), rgb(120, 140, 230)};

uint16_t shade(uint16_t c) {  // ~65% brightness of an RGB565 colour
  uint16_t r = (c >> 11) & 0x1F, g = (c >> 5) & 0x3F, b = c & 0x1F;
  return uint16_t(((r * 2 / 3) << 11) | ((g * 2 / 3) << 5) | (b * 2 / 3));
}

uint32_t animLength(Reaction r) {
  switch (r) {
    case Reaction::Eat: return 2400;
    case Reaction::Play: return 2000;
    case Reaction::Purr: return 1000;
    case Reaction::None: return 0;
    default: return 1600;
  }
}

float catScale(Stage s) {
  switch (s) {
    case Stage::Kitten: return 0.70f;
    case Stage::Young: return 0.86f;
    default: return 1.0f;
  }
}

const char* stageName(Stage s) {
  switch (s) {
    case Stage::Kitten: return "Kitten";
    case Stage::Young: return "Young cat";
    default: return "Adult cat";
  }
}

}  // namespace

void Ui::begin() {
  _stage.setColorDepth(16);
  if (!_stage.createSprite(W, STAGE_H)) {
    Serial.println("[ui] low memory, using 8-bit stage");
    _stage.setColorDepth(8);
    _stage.createSprite(W, STAGE_H);
  }
#if USE_RGB_LED
  for (int pin : {PIN_LED_R, PIN_LED_G, PIN_LED_B}) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);  // active low: off
  }
#endif
  Preferences room;
  if (room.begin("digicat_room", true)) {
    _coat = room.getUChar("coat", 0) % COAT_COUNT;
    _theme = room.getUChar("theme", 0) % THEME_COUNT;
    _best = room.getUChar("best", 0);
    room.end();
  }
  Preferences progress;
  if (progress.begin("digicat_extra", true)) {
    RoomProgress loaded{};
    if (progress.getBytesLength("room") == sizeof(loaded) &&
        progress.getBytes("room", &loaded, sizeof(loaded)) == sizeof(loaded) &&
        loaded.version == 1 && loaded.coins <= RoomProgress::MaxCoins &&
        loaded.stage <= 3 && loaded.watered <= 1 && loaded.companion <= 1 &&
        (loaded.owned & ~3) == 0 && (loaded.equipped & ~loaded.owned) == 0) _progress = loaded;
    progress.end();
  }
  Preferences extra;
  if (extra.begin("digicat_plus",true)) { RoomExtras e{}; if(extra.getBytes("extra",&e,sizeof(e))==sizeof(e)&&e.valid()) { if(e.version<3) { if(e.version==1) e.catMode=0; e.duoA=10; e.duoB=11; e.version=3; } _extras=e; } extra.end(); }
  loadLife();
  _pet.setCompanion(_progress.companion);
  _nextEvent = millis() + (_extras.catMode?4500:45000);
  _lastTouch = _lastMotion = millis();
  _nextWander = _lastTouch + 4000;
  if (_extras.catMode) _catX=_targetX=156;
  _partnerAt=_lastTouch; _partnerWander=_lastTouch+2000;
  redrawAll();
}

void Ui::update() {
  uint32_t now = millis();
  handleTouch();
  now = millis();

  advanceSocial(now);
  updateRoomProgress(now);
  if (_autoView && !_view && _mode==Mode::Play && !_touching && !_foodPending && !_chasing && now-_lastTouch>=120000UL) enterView();
  if (_mode == Mode::Play) {
    if (_pet.revision() != _seenRevision) {
      _seenRevision = _pet.revision();
      if (!_view) {drawHeader(false); drawStats(false); if (_pet.sleeping() != _shownSleeping) drawButtons();}
    }
    if (!_view && _pressedBtn >= 0 && now > _pressedUntil) {
      drawButton(_pressedBtn, false);
      _pressedBtn = -1;
    }
    // Animated scenes keep moving smoothly even after desktop idle dimming.
    const bool active = _event || _anim != Reaction::None || _walking || (_extras.catMode && _partnerWalking) || _chasing || _foodPending || _idleAction!=IdleAction::None;
    uint32_t frameMs = _pet.sleeping() ? 100 : active ? 40 : _brightness >= BRIGHTNESS_ACTIVE ? 50 : 100;
    if (now - _lastFrame >= frameMs) {
      _lastFrame = now;
      renderStage();
    }
  }

  if (_mode == Mode::MouseGame) updateMouseGame(now);
  updateBacklight();
  updateLed();
}

// --------------------------------------------------------------------------
// Static parts
// --------------------------------------------------------------------------

void Ui::redrawAll() {
  _lcd.fillScreen(BG);
  _shownHeader[0] = 0;
  for (auto& p : _shownPct) p = -1;
  drawHeader(true);
  drawStats(true);
  drawButtons();
  renderStage();
}

void Ui::drawHeader(bool force) {
  char info[24];
  uint32_t age = _pet.ageMinutes();
  if (age < 60) snprintf(info, sizeof(info), "%s %lum", stageName(_pet.stage()), (unsigned long)age);
  else if (age < 48 * 60) snprintf(info, sizeof(info), "%s %luh", stageName(_pet.stage()), (unsigned long)(age / 60));
  else snprintf(info, sizeof(info), "%s %lud", stageName(_pet.stage()), (unsigned long)(age / 1440));
  if (!force && strcmp(info, _shownHeader) == 0) return;
  strlcpy(_shownHeader, info, sizeof(_shownHeader));

  _lcd.fillRect(0, 0, W, HEADER_H, HEADER_BG);
  if (_extras.catMode) _lcd.fillRoundRect(3,3,25,27,6,rgb(100,77,124));
  drawHeart(_lcd, 15, 13, 6, pal::pink);
  _lcd.setTextColor(pal::white);
  _lcd.setFont(&fonts::FreeSansBold12pt7b);
  _lcd.setTextDatum(textdatum_t::middle_left);
  _lcd.drawString(_extras.catMode?"DuoCat":"DigiCat", 34, HEADER_H / 2 + 1);
  _lcd.setFont(&fonts::Font2);
  _lcd.setTextDatum(textdatum_t::middle_right);
  _lcd.setTextColor(rgb(210, 200, 235));
  _lcd.drawString(info, W - 8, HEADER_H / 2 + 1);
}

void Ui::drawStats(bool force) {
  const PetStats& st = _pet.stats();
  const int16_t values[4] = {st.food, st.fun, st.energy, st.health};
  if(force) _lcd.fillRect(0,HEADER_H,W,STAGE_Y-HEADER_H,BG);
  for(int i=0;i<4;++i){
    const int level=values[i]>500?2:values[i]>250?1:0;
    if(!force && level==_shownPct[i])continue;
    _shownPct[i]=level;
    const int x=48+i*48, y=(HEADER_H+STAGE_Y)/2;
    const uint16_t c=level==2?rgb(53,145,100):level==1?rgb(184,122,25):rgb(208,63,75);
    _lcd.fillRect(x-19,y-19,39,39,BG);
    switch(i){
      case 0:drawFish(_lcd,x,y,11,c);break;
      case 1:drawBall(_lcd,x,y,9,c);break;
      case 2:drawBolt(_lcd,x,y,11,c);break;
      case 3:drawHeart(_lcd,x,y-3,8,c);break;
    }
  }
}

void Ui::drawButtons() {
  _shownSleeping = _pet.sleeping();
  for (int i = 0; i < 3; i++) drawButton(i, _pressedBtn == i);
}

void Ui::drawButton(int i, bool pressed) {
  const int x = BTN_X[i], depth = 4, off = pressed ? depth : 0;
  const uint16_t c = BTN_COLOR[i];
  _lcd.fillRect(x, BTN_Y, BTN_W, BTN_H + depth, BG);
  _lcd.fillRoundRect(x, BTN_Y + depth, BTN_W, BTN_H, 10, shade(c));
  _lcd.fillRoundRect(x, BTN_Y + off, BTN_W, BTN_H, 10, c);

  const int ix = x + 16, iy = BTN_Y + off + BTN_H / 2;
  const char* label = "FEED";
  switch (i) {
    case 0: drawFish(_lcd, ix, iy, 11, pal::white); break;
    case 1: drawBall(_lcd, ix, iy, 8, pal::white); label = "PLAY"; break;
    case 2:
      drawMoon(_lcd, ix, iy, 8, pal::white, c);
      label = _pet.sleeping() ? "WAKE" : "SLEEP";
      break;
  }
  _lcd.setFont(&fonts::Font2);
  _lcd.setTextColor(pal::ink);
  _lcd.setTextDatum(textdatum_t::middle_center);
  _lcd.drawString(label, x + 46, iy + 1);
}

void Ui::drawConfirm() {
  _lcd.fillScreen(HEADER_BG);
  drawCatSitting(_lcd, W / 2, 150, CatPose{});
  _lcd.setTextColor(pal::white);
  _lcd.setTextDatum(textdatum_t::middle_center);
  _lcd.setFont(&fonts::FreeSansBold12pt7b);
  _lcd.drawString("Start over?", W / 2, 186);
  _lcd.setFont(&fonts::Font2);
  _lcd.drawString("Your cat will be a kitten again.", W / 2, 214);
  _lcd.fillRoundRect(16, 250, 96, 48, 10, pal::red);
  _lcd.fillRoundRect(128, 250, 96, 48, 10, pal::green);
  _lcd.setFont(&fonts::FreeSansBold9pt7b);
  _lcd.setTextColor(pal::white);
  _lcd.drawString("RESET", 64, 274);
  _lcd.drawString("KEEP", 176, 274);
}

// --------------------------------------------------------------------------
// The animated room (double buffered in a sprite, so it never flickers)
// --------------------------------------------------------------------------

void Ui::drawRoom(bool night) {
  auto& g = _stage;
  const uint16_t wall = night ? WALL_NIGHT : THEME_WALL[_theme];
  g.fillScreen(wall);
  g.fillRect(0, FLOOR_Y, W, STAGE_H - FLOOR_Y, night ? FLOOR_NIGHT : THEME_FLOOR[_theme]);
  g.drawFastHLine(0, FLOOR_Y, W, night ? shade(FLOOR_NIGHT) : shade(THEME_FLOOR[_theme]));

  // Window, top left
  const int wx = 18, wy = 48, ww = 50, wh = 59;
  const uint16_t frame = night ? rgb(90, 90, 140) : pal::white;
  const uint16_t sky = night ? rgb(16, 18, 50) : rgb(130, 200, 255);
  g.fillRoundRect(wx - 3, wy - 3, ww + 6, wh + 6, 4, frame);
  g.fillRect(wx, wy, ww, wh, sky);
  if (night) {
    drawMoon(g, wx + 32, wy + 14, 8, rgb(250, 240, 180), sky);
    g.drawPixel(wx + 10, wy + 8, pal::white);
    g.drawPixel(wx + 18, wy + 28, pal::white);
    g.drawPixel(wx + 40, wy + 34, pal::white);
  } else {
    g.fillCircle(wx + 38, wy + 12, 7, pal::yellow);
    g.fillEllipse(wx + 16, wy + 30, 10, 5, pal::white);
    g.fillEllipse(wx + 24, wy + 27, 8, 5, pal::white);
  }
  // Local animated weather, selectable independently of Wi-Fi.
  if (_extras.weather) {
    g.fillRect(wx,wy,ww,wh, _extras.weather==2 ? rgb(132,157,184) : rgb(66,85,119));
    const uint32_t tm=millis();
    for(int i=0;i<10;++i) {
      int px=wx+3+(i*13)%44, py=wy+3+int((tm/(_extras.weather==2?160:45)+i*9)%50);
      if(_extras.weather==2) g.fillCircle(px,py,1,pal::white);
      else g.drawWideLine(px,py,px-2,py+4,1,rgb(167,211,250));
    }
    if(_extras.weather==3 && tm%7000<130) { g.fillRect(wx,wy,ww,wh,rgb(235,230,255)); }
  }
  g.drawFastVLine(wx + ww / 2, wy, wh, frame);
  g.drawFastHLine(wx, wy + wh / 2, ww, frame);

  // Deep window sill, at a real landing height.
  g.fillRoundRect(12,social::WindowY,76,6,2,night?rgb(112,106,136):rgb(224,198,164));
  g.fillRect(23,social::WindowY+6,4,9,frame);g.fillRect(70,social::WindowY+6,4,9,frame);
  // Wooden skirting and a wide rug; the cat can move anywhere along it.
  g.fillRect(0, FLOOR_Y - 5, W, 5, night ? rgb(76,65,99) : rgb(217,188,153));
  g.fillEllipse(CAT_X, FLOOR_Y + 3, 105, 10, night ? rgb(105,77,120) : THEME_RUG[_theme]);
  g.drawFastHLine(24, FLOOR_Y + 3, 192, night ? rgb(125,93,145) : rgb(238,176,181));

  // Potted plant, left side.
  const uint16_t leaf = night ? rgb(56,112,101) : rgb(65,155,107);
  const uint16_t stem = night ? rgb(55,92,76) : rgb(45,115,73);
  if (_progress.stage >= 1) {
    int top = FLOOR_Y - (_progress.stage == 1 ? 38 : 53);
    g.drawWideLine(19, FLOOR_Y - 22, 18, top, 2, stem);
    g.fillEllipse(12, top + 8, 8, 5, leaf);
    if (_progress.stage >= 2) {
      g.fillEllipse(27, top + 4, 9, 5, leaf);
      g.fillEllipse(19, top - 4, 5, 8, leaf);
    }
    if (_progress.stage == 3) {
      for (int i = 0; i < 5; ++i) {
        float a = i * 2 * PI / 5;
        g.fillCircle(19 + int(cosf(a)*7), top - 9 + int(sinf(a)*7), 5, _extras.plantKind==1 ? pal::yellow : _extras.plantKind==2 ? pal::blue : pal::pink);
      }
      g.fillCircle(19, top - 9, 4, pal::yellow);
    }
  }
  if (_progress.watered) g.fillCircle(29, FLOOR_Y - 30, 3, pal::blue);
  g.fillTriangle(7, FLOOR_Y - 24, 32, FLOOR_Y - 24, 27, FLOOR_Y, night ? rgb(119,78,81) : rgb(198,112,79));
  g.fillTriangle(7, FLOOR_Y - 24, 27, FLOOR_Y, 12, FLOOR_Y, night ? rgb(119,78,81) : rgb(198,112,79));
  g.fillRoundRect(5, FLOOR_Y - 27, 29, 6, 2, night ? rgb(148,95,98) : rgb(223,137,100));

  // Small wall-mounted aquarium, animated fish and bubbles.
  const uint16_t water = night ? rgb(36,79,105) : rgb(106,203,216);
  g.fillRoundRect(165, 45, 62, 36, 5, frame);
  g.fillRect(168, 48, 56, 29, water);
  g.fillRect(168, 72, 56, 5, night ? rgb(95,87,77) : rgb(221,190,142));
  for(int i=0;i<=_extras.fishStage;++i) {
    int fx=196+int(sinf(millis()*0.0015f+i*2.1f)*16);
    drawFish(g,fx,54+i*8,5+_extras.fishStage/2,i==1?pal::blue:i==2?pal::pink:rgb(247,162,72));
  }
  if(_extras.fishFed) for(int i=0;i<3;++i) g.fillCircle(179+i*13,51,1,rgb(154,101,49));
  g.fillCircle(218, 68 - int((millis() / 200) % 15), 1, pal::white);
  g.fillRect(161, 81, 70, 4, night ? rgb(92,77,103) : rgb(171,128,94));

  // Three room styles, each with a distinctive decoration.
  if (!(visibleFurniture() & 1) && _theme == 1) {
    g.fillRoundRect(90, 48, 43, 26, 5, frame);
    drawHeart(g, 111, 58, 7, pal::pink);
  } else if (!(visibleFurniture() & 1) && _theme == 2) {
    g.fillRect(91, 74, 40, 4, frame);
    for (int i = 0; i < 3; ++i) {
      int x = 97 + i * 12;
      g.fillRoundRect(x - 4, 65, 8, 9, 2, rgb(198,112,79));
      g.fillEllipse(x, 60, 4, 7, leaf);
    }
  } else if (!(visibleFurniture() & 1)) {
    g.fillRoundRect(91, 53, 34, 20, 4, frame);
    drawMoon(g, 108, 62, 6, pal::yellow, frame);
  }
  if (_progress.equipped & RoomProgress::Lamp) {
    g.fillRect(218, FLOOR_Y - 50, 3, 48, frame);
    g.fillEllipse(220, FLOOR_Y - 2, 11, 3, frame);
    g.fillTriangle(210, FLOOR_Y - 60, 230, FLOOR_Y - 60, 236, FLOOR_Y - 43, pal::yellow);
    g.fillTriangle(210, FLOOR_Y - 60, 236, FLOOR_Y - 43, 204, FLOOR_Y - 43, pal::yellow);
  }
  if (visibleCushions()) {
    const int n=_extras.catMode?2:1;
    for(int i=0;i<n;++i){int x=n==1?120:i?154:83;uint16_t c=i?rgb(160,186,226):pal::pink;
      g.fillRoundRect(x-30,FLOOR_Y-10,60,13,6,c);
      g.fillRoundRect(x-25,FLOOR_Y-8,50,4,2,i?rgb(205,220,242):rgb(250,190,200));}
  }
  if (visibleFurniture() & 1) { // reinforced shelf with clear top surface
    g.fillRect(79,social::ShelfY,60,6,rgb(140,94,62));
    g.fillRect(83,social::ShelfY+6,4,19,rgb(140,94,62));g.fillRect(131,social::ShelfY+6,4,19,rgb(140,94,62));
    for(int i=0;i<4;++i) g.fillRect(89+i*10,social::ShelfY+7+(i%2)*4,7,15-(i%2)*4,i%2?pal::blue:pal::pink);
    g.fillRect(79,social::ShelfY+23,60,4,rgb(140,94,62));
  }
  if (visibleFurniture() & 2) { // stable top platform
    g.fillRect(191,social::TreeY+5,6,FLOOR_Y-social::TreeY-5,rgb(152,111,77));
    g.fillRoundRect(151,social::TreeY,58,6,3,pal::belly);
    g.fillRoundRect(163,FLOOR_Y-5,55,5,2,pal::belly);
    for(int i=0;i<5;++i)g.drawFastHLine(191,social::TreeY+10+i*7,6,rgb(191,151,111));
  }
  if(_festival) {
    const int top=49, tx=145;
    g.fillRect(tx-2,top+35,5,7,rgb(132,87,57));
    for(int i=0;i<3;++i) g.fillTriangle(tx,top+i*9,tx-10-i*3,top+17+i*9,tx+10+i*3,night?rgb(39,116,84):rgb(47,151,92));
    g.fillCircle(tx,top-1,3,pal::yellow);
    for(int i=0;i<5;++i) g.fillCircle(tx+(i%2?1:-1)*(3+i),top+10+i*5,2,i%2?pal::red:pal::yellow);
    for(int i=0;i<7;++i) {int x=8+i*36;g.fillCircle(x,31+(i%2)*2,2,i%2?pal::yellow:pal::red);}
    g.fillRoundRect(201,FLOOR_Y-13,13,12,2,pal::red);g.fillRect(206,FLOOR_Y-13,3,12,pal::yellow);
    g.fillRoundRect(216,FLOOR_Y-10,13,9,2,rgb(47,151,92));g.fillRect(221,FLOOR_Y-10,3,9,pal::yellow);
  }
  // Controls are drawn again after the cat so even an adult cannot cover them.
}

void Ui::drawRoomControls(bool night) {
  auto& g = _stage;
  const uint16_t control = night ? rgb(84,82,120) : pal::white;
  g.fillRoundRect(5, COAT_Y, 68, COAT_H, 6, control);
  g.setFont(&fonts::Font0);
  g.setTextColor(night ? pal::white : pal::ink);
  g.setTextDatum(textdatum_t::middle_center);
  char focus[10];
  if(_focusRunning) { unsigned left=(1500000UL-min<uint32_t>(millis()-_focusStart,1500000UL)+999)/1000; snprintf(focus,sizeof(focus),"%02u:%02u",left/60,left%60); }
  g.drawString(_focusRunning ? focus : _focusDone ? "BREAK!" : _clockValid ? _clockText : "HOME", 39, COAT_Y + 12);
  g.fillRoundRect(THEME_X, COAT_Y, THEME_W, COAT_H, 6, control);
  g.fillRoundRect(GAME_X, COAT_Y, GAME_W, COAT_H, 6, control);
  g.setFont(&fonts::Font0);
  g.setTextColor(night ? pal::white : pal::ink);
  g.setTextDatum(textdatum_t::middle_center);
  g.drawString("ROOM", THEME_X + THEME_W/2, COAT_Y + 12);
  g.drawString("GAMES", GAME_X + GAME_W/2, COAT_Y + 12);
  // Coat selector.
  g.fillRoundRect(COAT_X, COAT_Y, COAT_W, COAT_H, 6, night ? rgb(84,82,120) : pal::white);
  g.fillCircle(COAT_X + 9, COAT_Y + 12, 6, COAT_FUR[activeCoat()]);
  g.setFont(&fonts::Font0);
  g.setTextColor(night ? pal::white : pal::ink);
  g.setTextDatum(textdatum_t::middle_left);
  g.drawString("CATS", COAT_X + 17, COAT_Y + 12);
}

void Ui::renderStage() {
  const uint32_t now = millis();
  const float dtPose=float(min<uint32_t>(now-_poseAt,100));_poseAt=now;
  const float gazeStep=1.f-expf(-dtPose/180.f);
  const float liftStep=1.f-expf(-dtPose/90.f);
  if (_anim != Reaction::None && now - _animStart >= _animLen) _anim = Reaction::None;
  bool pads=_pet.sleeping() && _extras.catMode && (_progress.equipped&RoomProgress::Cushion);
  if(pads&&!_sleepPads) _sleepPadRight=_catX>=_partnerX;
  _sleepPads=pads;
  advanceSocial(now);
  moveCat(now);
  if (_extras.catMode) movePartner(now);
  const int catX = int(_catX + 0.5f);
  const float t = _anim == Reaction::None ? 0 : float(now - _animStart) / _animLen;  // 0..1

  const bool asleep = _pet.sleeping();
  const bool night = asleep || (_clockValid && _clockNight);
  drawRoom(night);

  CatPose pose;
  pose.scale = catScale(_pet.stage()) * (_extras.catMode ? 0.82f : 1.0f);
  pose.coat = activeCoat();
  pose.fur = COAT_FUR[pose.coat];
  pose.stripe = COAT_STRIPE[pose.coat];
  pose.stride = _walking ? sinf(now * 0.012f) : 0;
  const Mood mood = _pet.mood();
  if (mood == Mood::Sick) {
    pose.fur = pal::furSick;
    pose.stripe = pal::stripeSick;
  }
  pose.breathe = (sinf(now * 0.003f) + 1) * (asleep ? 1.5f : 0.7f);
  pose.ear = now%9700<420 ? 3.5f*sinf((now%9700)*PI/420.f) : 0;
  if(_walking) _dirA=_targetX<_catX?-1:1;
  _turnA+=((_walking?1.f:0.f)-_turnA)*gazeStep;
  _phaseA=fmodf(_phaseA+dtPose*.010f,2*PI);
  pose.direction=_dirA;pose.turn=_turnA;pose.walkPhase=_phaseA;
  pose.tail = sinf(now * 0.0025f);
  const bool duo = _extras.catMode == 1;

  // Idle life: blinking and looking around
  if (now >= _nextBlink) {
    _blinkUntil = now + 140;
    _nextBlink = now + random(2500, 6500);
  }
  if (now >= _nextLook) {
    _look = random(-3, 4);
    _nextLook = now + random(3000, 9000);
  }
  pose.look = _walking ? (_targetX < _catX ? -3 : 3) : _look;
  if (_chasing) pose.look = _touchX < catX ? -3 : 3;

  switch (mood) {
    case Mood::Happy: pose.mouth = CatPose::Mouth::Smile; pose.blush = true; break;
    case Mood::Ok: pose.mouth = CatPose::Mouth::Smile; break;
    case Mood::Sad: pose.eyes = CatPose::Eyes::Sad; pose.mouth = CatPose::Mouth::Frown; break;
    case Mood::Sick: pose.eyes = CatPose::Eyes::Sad; pose.mouth = CatPose::Mouth::Neutral; break;
    case Mood::Sleeping: break;
  }
  if (now < _blinkUntil && pose.eyes != CatPose::Eyes::Happy) pose.eyes = CatPose::Eyes::Closed;
  if (_idleAction != IdleAction::None && !asleep && _anim == Reaction::None) {
    const float phase = float(now - _idleStart) / 3000.0f;
    pose.eyes = CatPose::Eyes::Happy;
    if (_idleAction == IdleAction::Groom) {
      pose.groom = sinf(phase * PI * 3.0f);
      pose.groom = fabsf(pose.groom);
    } else if(_idleAction==IdleAction::Knead){
      pose.knead=sinf(phase*PI*8);pose.headLean=1.5f*sinf(phase*PI*4);pose.eyes=CatPose::Eyes::Happy;
    } else if(_idleAction==IdleAction::Roll){
      pose.roll=social::smooth(phase*4)*social::smooth((1-phase)*4);
    } else if(_idleAction==IdleAction::Ear){
      pose.ear=4*sinf(phase*PI*4);pose.eyes=phase>.4f&&phase<.65f?CatPose::Eyes::Closed:CatPose::Eyes::Open;
    } else if(_idleAction==IdleAction::Stretch) {
      pose.stretch = sinf(phase * PI);
      pose.mouth = phase > 0.3f && phase < 0.7f ? CatPose::Mouth::Open : CatPose::Mouth::Smile;
      pose.tail = -0.9f;
    }
  }

  int jump = _walking ? int(fabsf(pose.stride) * 3) : 0;
  if (_foodPending) drawFish(_stage, _foodX, FLOOR_Y - 5, 10, rgb(210,139,74));
  if (_chasing) {
    const int tx = constrain(_touchX, 8, W - 9);
    const int ty = constrain(_touchY - STAGE_Y, 12, FLOOR_Y - 8);
    drawBall(_stage, tx, ty, 7, pal::red);
  }
  const int headTop = FLOOR_Y - int(100 * pose.scale) - jump;

  switch (_anim) {
    case Reaction::Eat: {
      if (t < 0.80f) drawFish(_stage, _foodX, FLOOR_Y - 5, max(3, 10 - int(t * 9)), rgb(210,139,74));
      pose.look = _foodX < catX ? -3 : 3;
      pose.eyes = t > 0.8f ? CatPose::Eyes::Happy : CatPose::Eyes::Open;
      pose.mouth = ((now / 180) % 2 && t < 0.8f) ? CatPose::Mouth::Open : CatPose::Mouth::Smile;
      pose.nod=12*social::smooth(t*5)*social::smooth((1-t)*5)+2*sinf(t*PI*12);
      pose.headLean=( _foodX<catX?-1:1)*5*social::smooth(t*5)*social::smooth((1-t)*5);
      break;
    }
    case Reaction::Play: {
      float hop = fabsf(sinf(t * 3 * PI));
      jump = int(hop * 24);
      int bx = constrain(catX + 64 - int(t * 128), 9, W - 10);
      int by = FLOOR_Y - 8 - int(fabsf(cosf(t * 4 * PI)) * 40);
      drawBall(_stage, bx, by, 7, pal::red);
      pose.eyes = CatPose::Eyes::Happy;
      pose.mouth = CatPose::Mouth::Open;
      pose.look = bx < catX ? -3 : 3;
      break;
    }
    case Reaction::Purr:
      if (!asleep) {
        pose.eyes = CatPose::Eyes::Happy;
        pose.blush = true;
      }
      for (int i = 0; i < 3; i++) {
        float p = t * 1.4f - i * 0.2f;
        if (p < 0 || p > 1) continue;
        int hx = catX + (catX>150?-1:1)*(43+i*5) + int(sinf(p * 6 + i) * 4);
        drawHeart(_stage, constrain(hx,8,W-8), max(31,headTop + 22 - int(p * 28)), 5 + i % 2, pal::red);
      }
      break;
    case Reaction::NotHungry:
    case Reaction::TooTired:
      pose.look = (now / 150) % 2 ? -3 : 3;  // shakes head
      pose.mouth = CatPose::Mouth::Neutral;
      break;
    default:
      break;
  }

  int bubbleTop1=headTop,bubbleTop2=headTop;

  if (duo) {
    CatPose p2=pose;
    p2.coat=_extras.duoB; p2.fur=COAT_FUR[p2.coat]; p2.stripe=COAT_STRIPE[p2.coat];
    if(mood==Mood::Sick) { p2.fur=pal::furSick; p2.stripe=pal::stripeSick; }
    int x2=int(_partnerX+0.5f), y2=FLOOR_Y-7;
    p2.scale=pose.scale*0.94f; p2.tail=sinf(now*0.003f+1.7f);
    p2.stride=_partnerWalking ? sinf(now*0.012f+1.4f) : 0;
    p2.look=catX<x2?-3:3; p2.groom=0; p2.stretch=0;p2.roll=0;p2.knead=0;p2.nod=0;p2.headLean=0;
    p2.breathe=(sinf(now*.003f+1.2f)+1)*(asleep?1.5f:.7f);p2.ear=(now+2100)%9700<420?3.5f*sinf(((now+2100)%9700)*PI/420.f):0;
    if(_partnerWalking)_dirB=_partnerTarget<_partnerX?-1:1;
    _turnB+=((_partnerWalking?1.f:0.f)-_turnB)*gazeStep;_phaseB=fmodf(_phaseB+dtPose*.010f,2*PI);
    p2.direction=_dirB;p2.turn=_turnB;p2.walkPhase=_phaseB;
    if(_personality && !asleep && _anim==Reaction::None && !socialActive()) {
      if(mood==Mood::Happy||mood==Mood::Ok) {pose.blush=false;pose.mouth=CatPose::Mouth::Neutral;p2.blush=true;}
      if(!_partnerWalking && (now/1000)%23>=19) {p2.groom=fabsf(sinf(now*0.009f));p2.eyes=CatPose::Eyes::Happy;}
      else if(now%4300<130) p2.eyes=CatPose::Eyes::Closed;
    }
    int hop2=_partnerWalking ? int(fabsf(p2.stride)*3) : 0;
    const bool together=socialActive() && !asleep;
    const uint32_t elapsed=now-_eventStart;
    const social::Scene scene=social::scene(_event,elapsed);
    const bool near=abs(catX-x2)<78 && fabsf(_targetX-_catX)<2.f && fabsf(_partnerTarget-_partnerX)<2.f;
    const int towardPartner=x2<catX?-1:1;
    bool napping=false, heart=false, box=false,rearA=false,rearB=false;
    float goalA=0,goalB=0;
    if(together) {
      pose.look=x2<catX?-3:3;
      p2.look=catX<x2?-3:3;
      const float wave=fabsf(sinf(elapsed*0.0045f));
      const float envelope=social::smooth((float(elapsed)-2300)/650)*social::smooth((8000-float(elapsed))/700);
      if(scene.action && social::needsArrival(_event) && _sceneArrived && near) {pose.turn=p2.turn=0;pose.stride=p2.stride=0;}
      if(social::elevated(_event)) {
        // The landing pose must not keep walking in mid-air.
        CatPose& cp=(_event==21?_socialMainRight:!_socialMainRight)?pose:p2;
        if(elapsed>=2050&&elapsed<3400){cp.turn=0;cp.stride=0;cp.stretch=.42f*social::smooth((elapsed-2050)/350.f)*social::smooth((3400-elapsed)/600.f);}
        if(elapsed>=3400&&elapsed<9000){cp.turn=0;cp.stride=0;}
      }
      switch(_event) {
        case 5: // approach, snuggle, separate
          if(scene.action && near) { pose.eyes=p2.eyes=CatPose::Eyes::Happy;pose.blush=p2.blush=true;pose.stretch=p2.stretch=0.16f*wave;pose.headLean=towardPartner*5*wave;p2.headLean=-towardPartner*5*wave;heart=true; }
          break;
        case 6: // follow the leader with alternating steps
          if(_walking) jump+=int(wave*5);
          if(_partnerWalking) hop2+=int(fabsf(sinf(elapsed*0.0045f+1.5f))*5);
          pose.look=_targetX<_catX?-3:3;p2.look=_partnerTarget<_partnerX?-3:3;
          break;
        case 7: // take turns grooming
          if(scene.action && near) { bool turn=(elapsed/1900)%2;CatPose& groomer=turn?pose:p2;CatPose& receiver=turn?p2:pose;groomer.groomSide=turn?towardPartner:-towardPartner;groomer.groom=.45f*wave;groomer.headLean=(turn?towardPartner:-towardPartner)*(4+6*wave);groomer.lick=(turn?towardPartner:-towardPartner)*wave;groomer.nod=3*wave;receiver.headLean=(turn?-towardPartner:towardPartner)*2*wave;receiver.eyes=CatPose::Eyes::Happy;receiver.blush=true;heart=true; }
          break;
        case 8: // pass a bouncing toy between the cats
          drawBall(_stage,scene.toyX,FLOOR_Y-scene.toyY,7,pal::red);
          pose.look=scene.toyX<catX?-3:3;p2.look=scene.toyX<x2?-3:3;
          if(scene.action) { if((elapsed/550)%2){pose.reach=wave;pose.reachSide=towardPartner;}else{p2.reach=wave;p2.reachSide=-towardPartner;} }
          break;
        case 9: // watch a bird by the window
          pose.look=p2.look=-3;
          if(scene.action){int bx=34+int(sinf(elapsed*0.003f)*14),by=61+int(cosf(elapsed*0.004f)*6);_stage.fillEllipse(bx,by,4,2,pal::ink);_stage.drawWideLine(bx,by,bx-4,by-3,1,pal::ink);_stage.drawWideLine(bx,by,bx+4,by-3,1,pal::ink);}
          break;
        case 10: // look towards the aquarium; alternate little paw taps
          pose.look=p2.look=3;
          if(scene.action){if((elapsed/1600)%2){pose.reach=wave*0.7f;pose.reachSide=1;}else{p2.reach=wave*0.7f;p2.reachSide=1;}}
          break;
        case 11: // sneak up, surprise, then settle
          if(elapsed<3500){p2.stretch=0.42f;pose.look=3;}
          else if(elapsed<4700){jump+=int(fabsf(sinf((elapsed-3500)*0.004f))*15);pose.eyes=CatPose::Eyes::Open;pose.mouth=CatPose::Mouth::Open;}
          else if(scene.action && near){pose.eyes=p2.eyes=CatPose::Eyes::Happy;heart=true;}
          break;
        case 12: // paws meet in the middle
          if(scene.action && near){pose.reach=p2.reach=wave;pose.reachSide=towardPartner;p2.reachSide=-towardPartner;pose.eyes=p2.eyes=CatPose::Eyes::Happy;heart=wave>0.65f;}
          break;
        case 13: // voluntary short nap, does not alter sleep/statistics
          napping=scene.action && near;break;
        case 15: // kiss: alternate lean-in and blush
        case 16: // cuddle: synchronized closed eyes and raised paws
        case 17: // lick the other cat's cheek
          if(scene.action && near){
            pose.eyes=p2.eyes=CatPose::Eyes::Happy;pose.blush=p2.blush=true;heart=true;
            if(_event==15){p2.stretch=0.15f*wave;p2.mouth=wave>.55f?CatPose::Mouth::Open:CatPose::Mouth::Smile;}
            if(_event==16){pose.reach=p2.reach=.75f*wave;pose.reachSide=towardPartner;p2.reachSide=-towardPartner;}
            if(_event==17){bool turn=(elapsed/1500)%2; CatPose& a=turn?pose:p2; a.groom=.20f*wave;a.groomSide=turn?towardPartner:-towardPartner;a.headLean=a.groomSide*(5+7*wave);a.lick=a.groomSide*wave;a.nod=4*wave;a.mouth=wave>.65f?CatPose::Mouth::Open:CatPose::Mouth::Smile;}
          }break;
        case 18:
          if(elapsed>=3200&&elapsed<6500){pose.look=-towardPartner*3;p2.look=towardPartner*3;pose.mouth=p2.mouth=CatPose::Mouth::Frown;pose.blush=p2.blush=false;}
          else if(elapsed>=6500&&near){pose.eyes=p2.eyes=CatPose::Eyes::Happy;heart=true;}
          break;
        case 19: box=scene.action && near; if(box){p2.stretch=.45f;pose.look=towardPartner*3;}break;
        case 20: // two cushions, each cat settles on its own
          napping=scene.action && near;break;
        case 21: case 22: case 23: {
          // Right cat uses tree, left cat uses window or bookshelf. The other stays on the rug.
          bool mainClimbs=_event==21?_socialMainRight:!_socialMainRight;
          float lift=social::perchLift(_event,elapsed,FLOOR_Y);
          if(mainClimbs){goalA=lift;pose.look=_event==22?-2:0;}
          else {goalB=lift;p2.look=_event==22?-2:0;}
          if(elapsed>=3600&&elapsed<7500){
            CatPose& climber=mainClimbs?pose:p2;climber.stride=0;
            if(_event==22){rearA=mainClimbs;rearB=!mainClimbs;}
            else {climber.eyes=wave>.8f?CatPose::Eyes::Happy:CatPose::Eyes::Open;climber.reach=.5f*wave;}
          }break;
        }
        case 24: if(scene.action){rearA=((elapsed/2100)%2)==0;rearB=!rearA;heart=wave>.8f;}break;
        case 25: if(scene.action&&near){pose.eyes=p2.eyes=CatPose::Eyes::Happy;pose.stretch=.35f*wave;p2.stretch=.25f*wave;napping=elapsed>4700;}break;
        case 26: // alternate kneading paws, with offset rhythm
          if(scene.action&&near){pose.knead=sinf(elapsed*.009f)*envelope;p2.knead=sinf(elapsed*.009f+1.7f)*envelope;pose.stretch=p2.stretch=.22f*envelope;pose.nod=2*wave*envelope;p2.nod=2*fabsf(sinf(elapsed*.0045f+1))*envelope;pose.eyes=p2.eyes=CatPose::Eyes::Happy;}
          break;
        case 27: // one cat rolls over, the other gently investigates
          if(scene.action&&near){p2.roll=envelope;pose.look=towardPartner*2;pose.reach=.65f*wave*envelope;pose.reachSide=towardPartner;heart=true;}
          break;
        case 28: // alternating paw strokes against the tree
          if(scene.action && _sceneArrived){CatPose& scratcher=_socialMainRight?pose:p2;scratcher.turn=0;scratcher.scratch=envelope;scratcher.scratchX=(194.f-(_socialMainRight?catX:x2))/scratcher.scale;scratcher.scratchBase=(130.f-(_socialMainRight?FLOOR_Y:y2))/scratcher.scale;scratcher.reach=(.4f+.6f*wave)*envelope;scratcher.reachSide=1;scratcher.look=2;scratcher.nod=2*wave;}
          break;
        case 29: // a slow blink answered by the other cat
          if(scene.action&&near){uint32_t phase=(elapsed-2300)%2600; if(phase<900)pose.eyes=CatPose::Eyes::Closed;if(phase>=650&&phase<1550)p2.eyes=CatPose::Eyes::Closed;pose.headLean=towardPartner*2*envelope;p2.headLean=-towardPartner*2*envelope;heart=phase>1550;}
          break;
        case 14: { // shared butterfly chase
          int bx=scene.toyX, by=FLOOR_Y-scene.toyY, wing=2+int(fabsf(sinf(elapsed*0.019f))*6);
          _stage.fillEllipse(bx-wing,by,wing,4,pal::pink);_stage.fillEllipse(bx+wing,by,wing,4,pal::yellow);_stage.fillRect(bx,by-3,2,7,pal::ink);
          pose.look=bx<catX?-3:3;p2.look=bx<x2?-3:3;break;
        }
      }
    }
    // Ease gaze and height on scene transitions; never shift the entire eyes.
    _gazeA+=(pose.look-_gazeA)*gazeStep;_gazeB+=(p2.look-_gazeB)*gazeStep;
    pose.look=_gazeA;p2.look=_gazeB;
    if(together && social::elevated(_event)) { _liftA=goalA;_liftB=goalB;if(goalA>0)jump=0;if(goalB>0)hop2=0; }
    else { _liftA+=(goalA-_liftA)*liftStep;_liftB+=(goalB-_liftB)*liftStep;
      if(fabsf(goalA-_liftA)<.5f)_liftA=goalA;if(fabsf(goalB-_liftB)<.5f)_liftB=goalB; }
    // For an elevated partner, base its paws on the exact surface, not the depth-offset floor.
    int floorA=FLOOR_Y-int(_liftA+.5f)-jump;
    int floorB=y2-int(_liftB+.5f)+int(7*min(1.f,_liftB/20.f))-hop2;
    if(napping||asleep){floorA=FLOOR_Y;floorB=(_sleepPads||(_event==20&&napping))?FLOOR_Y:y2;}
    _drawY1=floorA;_drawY2=floorB;
    bubbleTop1=floorA-int((asleep||napping?55:100)*pose.scale);
    bubbleTop2=floorB-int((asleep||napping?55:100)*p2.scale);
    bool male=_tomcat && _pet.stage()==Stage::Adult;
    auto drawOne=[&](int x,int y,const CatPose& cp,bool rear,bool main){
      bool walkingToPad=_sleepPads && fabsf(x-(main?(_sleepPadRight?154:83):(_sleepPadRight?83:154)))>2;
      if(walkingToPad){CatPose walk=cp;walk.turn=1;walk.direction=(main?(_sleepPadRight?154:83):(_sleepPadRight?83:154))>x?1:-1;walk.stride=sinf(now*.012f);walk.eyes=CatPose::Eyes::Open;drawCatSitting(_stage,x,y,walk);}
      else if(asleep||napping)drawCatSleeping(_stage,x,y,cp);
      else if(rear)drawCatRear(_stage,x,y,cp,male);
      else drawCatSitting(_stage,x,y,cp);
    };
    // Paint rear/highest cat first so foreground paws never get hidden by it.
    if(floorA<floorB){drawOne(catX,floorA,pose,rearA,true);drawOne(x2,floorB,p2,rearB,false);}
    else{drawOne(x2,floorB,p2,rearB,false);drawOne(catX,floorA,pose,rearA,true);}
    if(asleep||napping){_stage.setFont(&fonts::Font2);_stage.setTextColor(night?pal::white:pal::ink);_stage.setTextDatum(textdatum_t::middle_center);_stage.drawString("z Z",(catX+x2)/2,FLOOR_Y-63-int(fabsf(sinf(now*.002f))*9));}
    else {
      if(box){int bx=x2;_stage.fillRoundRect(bx-23,FLOOR_Y-26,46,27,3,rgb(183,130,82));_stage.drawFastHLine(bx-21,FLOOR_Y-24,42,rgb(235,193,136));_stage.fillRect(bx-2,FLOOR_Y-22,4,20,rgb(222,177,120));}
      if(heart || _anim==Reaction::Purr) drawHeart(_stage,constrain((catX+x2)/2,12,W-12),FLOOR_Y-int(100*pose.scale)-12-int(fabsf(sinf(now*.003f))*10),6,pal::red);
    }
  } else if (asleep) {
    _liftA=_liftB=0;
    _drawY1=FLOOR_Y;
    drawCatSleeping(_stage, catX, FLOOR_Y, pose);
    // Floating "z z Z"
    _stage.setTextColor(pal::white);
    _stage.setTextDatum(textdatum_t::middle_center);
    for (int i = 0; i < 3; i++) {
      float p = fmodf(now * 0.0004f + i / 3.0f, 1.0f);
      if (p > 0.6f) _stage.setFont(&fonts::FreeSansBold9pt7b);
      else _stage.setFont(&fonts::Font2);
      _stage.drawString("z", catX - 30 + int(p * 40), FLOOR_Y - 50 - int(p * 50));
    }
  } else {
    _liftA=_liftB=0;
    _gazeA+=(pose.look-_gazeA)*gazeStep;pose.look=_gazeA;
    _drawY1=FLOOR_Y-jump;
    if(_idleAction==IdleAction::Turn && _anim==Reaction::None)drawCatRear(_stage,catX,_drawY1,pose,_tomcat && _pet.stage()==Stage::Adult);
    else drawCatSitting(_stage, catX, _drawY1, pose);
  }

  if (_event == 4 && !asleep) {
    int bx=120+int(sinf(now*0.002f)*62), by=65+int(cosf(now*0.003f)*13), wing=2+int(fabsf(sinf(now*0.019f))*6);
    _stage.fillEllipse(bx-wing,by,wing,5,pal::pink); _stage.fillEllipse(bx+wing,by,wing,5,pal::yellow); _stage.fillRect(bx,by-3,2,8,pal::ink);
  }
  if (_event && !asleep && _liftA<15 && _liftB<15) {
    if (_event == 1) {
      int bx = 80 + int((now - _eventStart) / 35) % 100;
      _stage.fillCircle(bx, FLOOR_Y - 6, 3, pal::ink);
      _stage.drawWideLine(bx-4,FLOOR_Y-8,bx+4,FLOOR_Y-4,1,pal::ink);
    } else if (_event == 3) drawBall(_stage, 205, FLOOR_Y - 4, 6, pal::red);
    _stage.fillRoundRect(48, 32, 144, 13, 4, pal::white);
    _stage.setFont(&fonts::Font0);
    _stage.setTextColor(pal::ink);
    _stage.setTextDatum(textdatum_t::middle_center);
    _stage.drawString(social::label(_event), 120, 38);
  }
  if (_roomMessage[0] && now-_messageAt<2300) {
    _stage.fillRoundRect(39,32,162,13,4,pal::white);_stage.setFont(&fonts::Font0);_stage.setTextColor(pal::ink);_stage.setTextDatum(textdatum_t::middle_center);_stage.drawString(_roomMessage,120,38);
  }
  if(_moodBubbles && _liftA<15 && _liftB<15 && !_foodPending && !_chasing && !(_roomMessage[0] && now-_messageAt<2300)) {
    const char* msg=nullptr;
    bool second=duo && ((now/3400)%2);
    if(asleep) {if(now%6800<1900) msg="Zzz...";}
    else if(_anim==Reaction::WokeUp) msg="Good morning!";
    else if(_anim==Reaction::Purr) msg="Purrr!";
    else if(_anim==Reaction::Eat) msg="Yummy!";
    else if(_anim==Reaction::TooTired) msg="So tired...";
    else if(_anim==Reaction::NotHungry) msg="I'm full";
    else if(_anim==Reaction::Play) msg="Wheee!";
    else if(socialActive() && now%3400<1600) {
      if(_event==18) msg=now-_eventStart<6500?"Hmph!":"Friends?";
      else if(_event==7||_event==17) msg=second?"So cozy!":"Hold still";
      else if(_event==19) msg=second?"My box!":"Where?";
      else if(_event==26)msg="So soft!";
      else if(_event==27)msg=second?"Belly rub?":"Mew?";
      else if(_event==28)msg="Scratch!";
      else if(_event==29)msg="Love you!";
      else msg=second?"Mew!":"Purr...";
    } else if(!_event && now%6800<1800) {
      const PetStats& st=_pet.stats();
      if(st.food<250)msg="Hungry...";else if(st.energy<200)msg="Sleepy...";else if(st.health<300)msg="Not well";else if(st.fun<250)msg="Play?";
      else if(mood==Mood::Happy)msg=second&&_personality?"Love you!":"Happy!";
      else msg=second&&_personality?"Come here!":_personality&&duo?"Hmm...":"Meow";
    }
    if(msg) {int xx=second?int(_partnerX):catX;int top=asleep?FLOOR_Y-55:second?bubbleTop2:bubbleTop1; moodBubble(xx,top,msg);}
  }
  if(!_view) drawRoomControls(night);
  _stage.pushSprite(&_lcd, 0, _view?69:STAGE_Y);
}

void Ui::drawBubble(int x, int y, Reaction what) {
  auto& g = _stage;
  g.fillRoundRect(x, y, 40, 30, 10, pal::white);
  g.fillTriangle(x + 6, y + 24, x + 16, y + 28, x - 2, y + 38, pal::white);
  const int cx = x + 20, cy = y + 15;
  switch (what) {
    case Reaction::Eat: drawFish(g, cx, cy, 12, rgb(240, 140, 60)); break;
    case Reaction::Play: drawBall(g, cx, cy, 8, pal::red); break;
    case Reaction::FellAsleep: drawMoon(g, cx, cy, 9, pal::blue, pal::white); break;
    case Reaction::NotHungry:
      drawFish(g, cx, cy, 12, rgb(240, 140, 60));
      g.drawWideLine(cx - 10, cy - 9, cx + 10, cy + 9, 1.5f, pal::red);
      break;
    case Reaction::TooTired:
      drawBolt(g, cx, cy, 10, rgb(190, 190, 190));
      break;
    case Reaction::WokeUp:
      g.setFont(&fonts::FreeSansBold12pt7b);
      g.setTextColor(pal::ink);
      g.setTextDatum(textdatum_t::middle_center);
      g.drawString("!", cx, cy);
      break;
    default: break;
  }
}

// --------------------------------------------------------------------------
// Touch
// --------------------------------------------------------------------------

Ui::Hit Ui::hitTest(int x, int y) const {
  if (_mode == Mode::ConfirmReset) {
    if (y >= 240) return x < W / 2 ? Hit::Yes : Hit::No;
    return Hit::None;
  }
  if (y < HEADER_H) return _extras.catMode && x<31 ? Hit::Social : Hit::Header;
  if (y >= BTN_Y - 4) {
    for (int i = 0; i < 3; i++)
      if (x >= BTN_X[i] - 3 && x < BTN_X[i] + BTN_W + 3) return Hit(i);
    return Hit::None;
  }
  if (y >= STAGE_Y && y < STAGE_Y + STAGE_H) {
    const int sy = y - STAGE_Y;
    if (sy >= COAT_Y && sy < COAT_Y + COAT_H) {
      if (x >= 5 && x < 73) return Hit::Menu;
      if (x >= COAT_X && x < COAT_X + COAT_W) return Hit::Color;
      if (x >= THEME_X && x < THEME_X + THEME_W) return Hit::Theme;
      if (x >= GAME_X && x < GAME_X + GAME_W) return Hit::Mouse;
    }
    const float scale = catScale(_pet.stage()) * (_extras.catMode ? 0.82f : 1.0f);
    if (_extras.catMode && abs(x-int(_partnerX))<=int(48*scale*0.94f) && sy>=_drawY2-int((_pet.sleeping()?55:104)*scale*0.94f) && sy<=_drawY2+3) return Hit::Cat;
    if (abs(x - int(_catX)) <= int(48 * scale) && sy >= _drawY1 - int((_pet.sleeping() ? 55 : 104) * scale) && sy <= _drawY1 + 3) return Hit::Cat;
    if(x>=165&&x<=227&&sy>=45&&sy<=81) return Hit::Aquarium;
    if(x>=5&&x<=34&&sy>=FLOOR_Y-30&&sy<=FLOOR_Y+4) return Hit::Plant;
    if(_extras.catMode){
      if(x>=12&&x<=88&&sy>=46&&sy<=social::WindowY+5)return Hit::Window;
      if((_extras.furnitureOn&1)&&x>=79&&x<=139&&sy>=social::ShelfY&&sy<=social::ShelfY+27)return Hit::Shelf;
      if((_extras.furnitureOn&2)&&x>=151&&x<=209&&sy>=social::TreeY&&sy<=FLOOR_Y-5)return Hit::Tree;
    }
    return Hit::Room;
  }
  return Hit::None;
}

void Ui::cancelRoomAction() {
  cancelIdle();
  _foodPending = false;
  _chasing = false;
  stopSocial(millis());
  _event=0;
  _targetX = _catX;
  _nextWander = millis() + 4000;
}

void Ui::placeFish(int x) {
  if (_foodPending || _anim == Reaction::Eat) return; // only one fish at a time
  if (_pet.sleeping() || _pet.stats().food > 900) { react(_pet.feed()); return; }
  cancelIdle();
  _chasing = false;
  _anim = Reaction::None;
  _foodX = constrain(x, 18, W - 19);
  // Stop just beside the fish so it remains visible while the cat chews.
  const int offset = int(34 * catScale(_pet.stage()) * (_extras.catMode ? 0.82f : 1.0f));
  _targetX = constrain(_foodX + (_foodX < _catX ? offset : -offset), CAT_MIN, CAT_MAX);
  _foodPending = true;
}

void Ui::cancelIdle() {
  if (_idleAction != IdleAction::None) {
    _idleAction = IdleAction::None;
    _nextWander = millis() + 3500;
  }
}

void Ui::cycleTheme() {
  _theme = (_theme + 1) % THEME_COUNT;
  Preferences room;
  if (room.begin("digicat_room", false)) {
    room.putUChar("theme", _theme);
    room.end();
  }
}

void Ui::startMouseGame() {
  if (_pet.sleeping() || _pet.stats().energy < PLAY_ENERGY + 30) {
    react(_pet.sleeping() ? Reaction::Snore : Reaction::TooTired);
    return;
  }
  cancelRoomAction();
  _anim = Reaction::None;
  _pressedBtn = -1;
  _score = 0;
  _gameDone = _gameReward = false;
  _mode = Mode::MouseGame;
  _gameStart = _gameFrame = millis();
  spawnMouse(_gameStart);
  _lcd.fillScreen(BG);
  _lcd.fillRect(0, 0, W, HEADER_H, HEADER_BG);
  _lcd.setFont(&fonts::FreeSansBold12pt7b);
  _lcd.setTextColor(pal::white);
  _lcd.setTextDatum(textdatum_t::middle_center);
  _lcd.drawString(_gameKind==0?"Catch the mouse!":_gameKind==1?"Butterfly chase":"Fish splash", 120, 17);
  _lcd.setFont(&fonts::Font2);
  _lcd.setTextColor(pal::ink);
  _lcd.drawString("Tap targets for 20 seconds", 120, 47);
  _lcd.drawString("Catch 3+ for one play reward", 120, 65);
  _lcd.fillRoundRect(30, BTN_Y, 180, BTN_H, 10, HEADER_BG);
  _lcd.setTextColor(pal::white);
  _lcd.drawString("BACK TO ROOM", 120, BTN_Y + 23);
  drawMouseGame(_gameStart);
}

void Ui::spawnMouse(uint32_t now) {
  // Move to a distinct position after every hit or timeout.
  int oldX = _mouseX, oldY = _mouseY;
  for (int i = 0; i < 8; ++i) {
    _mouseX = random(26, W - 25);
    _mouseY = random(43, STAGE_H - 20);
    if (abs(_mouseX - oldX) > 48 || abs(_mouseY - oldY) > 38) break;
  }
  if (abs(_mouseX - oldX) <= 48 && abs(_mouseY - oldY) <= 38) {
    _mouseX = oldX < 120 ? 202 : 38;
  }
  _mouseStart = now;
}

void Ui::updateMouseGame(uint32_t now) {
  if (!_gameDone && now - _gameStart >= GAME_MS) {
    _gameDone = true;
    if (_score >= GAME_GOAL) _gameReward = _pet.play() == Reaction::Play;
    if (_gameReward) { _progress.reward(unsigned(_score) * 2); saveProgress(); }
    if (_gameKind && _score>_extraBest[_gameKind-1]) {_extraBest[_gameKind-1]=_score;saveLife();}
    if (!_gameKind && _score > _best) {
      _best = _score;
      Preferences room;
      if (room.begin("digicat_room", false)) {
        room.putUChar("best", _best);
        room.end();
      }
    }
    drawMouseGame(now);
    return;
  }
  if (_gameDone) return;
  if (now - _mouseStart >= MOUSE_MS) {spawnMouse(now);_gameFrame=now;drawMouseGame(now);return;}
  if (now - _gameFrame >= 50) {
    _gameFrame = now;
    drawMouseGame(now);
  }
}

void Ui::drawMouseGame(uint32_t now) {
  auto& g = _stage;
  g.fillScreen(THEME_WALL[_theme]);
  g.setTextDatum(textdatum_t::middle_center);
  g.setTextColor(pal::ink);
  g.setFont(&fonts::Font2);
  char text[40];
  const uint32_t elapsed = now - _gameStart;
  const unsigned seconds = elapsed >= GAME_MS ? 0 : unsigned((GAME_MS - elapsed + 999) / 1000);
  snprintf(text, sizeof(text), "Score: %u    Time: %us", unsigned(_score), seconds);
  g.drawString(text, 120, 12);
  if (_gameDone) {
    CatPose pose;
    pose.scale = 0.75f;
    pose.coat=activeCoat(); pose.fur = COAT_FUR[pose.coat]; pose.stripe = COAT_STRIPE[pose.coat];
    pose.eyes = CatPose::Eyes::Happy;
    drawCatSitting(g, 120, 100, pose);
    g.setFont(&fonts::Font2);
    g.setTextColor(pal::ink);
    g.drawString(_gameReward ? "Nice! Play reward earned" : _score < GAME_GOAL ? "Try again: catch 3 targets" : "Cat is too tired for reward", 120, 119);
    if (_gameReward) snprintf(text, sizeof(text), "Best: %u   +%u coins", unsigned(_gameKind?_extraBest[_gameKind-1]:_best), unsigned(_score)*2);
    else snprintf(text, sizeof(text), "Best: %u", unsigned(_gameKind?_extraBest[_gameKind-1]:_best));
    g.drawString(text, 120, 141);
  } else {
    g.fillRect(8, 24, 224, 4, pal::white);
    g.fillRect(8, 24, int(224UL * (GAME_MS - elapsed) / GAME_MS), 4, pal::green);
    const int x = gameTargetX(now), y = gameTargetY(now);
    if(_gameKind==1){int wing=5+int(fabsf(sinf(now*.018f))*8);g.fillEllipse(x-wing,y,wing,8,pal::pink);g.fillEllipse(x+wing,y,wing,8,pal::yellow);g.fillRect(x-1,y-6,3,12,pal::ink);}
    else if(_gameKind==2){drawFish(g,x,y,15,pal::blue);g.fillCircle(x+17,y-7,2,pal::white);}
    else {
    const uint16_t fur = rgb(126,132,155);
    g.fillEllipse(x, y + 9, 18, 4, shade(THEME_WALL[_theme]));
    g.drawWideLine(x + 10, y + 1, x + 20, y - 7, 2, pal::pink);
    g.fillEllipse(x + 3, y, 13, 8, fur);
    g.fillCircle(x - 8, y - 4, 7, fur);
    g.fillCircle(x - 9, y - 9, 5, pal::pink);
    g.fillCircle(x - 14, y - 2, 2, pal::ink);
    g.fillCircle(x - 16, y + 2, 2, pal::pink);
    }
  }
  g.pushSprite(&_lcd, 0, STAGE_Y);
}

void Ui::exitMouseGame() {
  _mode = Mode::Play;
  _anim = Reaction::None;
  _lastMotion = millis();
  _nextWander = _lastMotion + 4000;
  redrawAll();
}

void Ui::moveCat(uint32_t now) {
  const uint32_t dt = min<uint32_t>(now - _lastMotion, 100);
  _lastMotion = now;
  if (_pet.sleeping()) {
    cancelIdle();
    if(_extras.catMode && (_progress.equipped&RoomProgress::Cushion)){
      _targetX=_sleepPadRight?154:83;
      float d=_targetX-_catX,step=dt*.07f;
      _catX+=fabsf(d)<=step?d:(d>0?step:-step);
    }
    if (_foodPending || _chasing) cancelRoomAction();
    _targetX = _catX;
    _walking = false;
    if (_anim == Reaction::Eat || _anim == Reaction::Play) _anim = Reaction::None;
    return;
  }
  if (_idleAction != IdleAction::None) {
    if (now - _idleStart < 3000) { _walking = false; return; }
    cancelIdle();
    _nextWander = now + 2500;
  }
  if (socialActive()) {
    const auto scene=social::scene(_event,now-_eventStart);
    _targetX=_socialMainRight?scene.a:scene.b;
  } else if (_chasing) _targetX = constrain(_touchX, CAT_MIN, CAT_MAX);
  else if (_event==4 && !_touching && !_foodPending && _anim==Reaction::None) { _targetX=constrain(120+int(sinf(now*0.002f)*62), CAT_MIN,CAT_MAX); }
  else if (!_foodPending && _anim == Reaction::None && !_touching && int32_t(now - _nextWander) >= 0) {
    // On roughly half the idle events, perform a quiet self-care animation.
    const long choice = random(0, 10);
    if (choice < 6 && fabsf(_targetX - _catX) <= 1.0f) {
      _idleAction = choice==0?IdleAction::Groom:choice==1?IdleAction::Stretch:choice==2?IdleAction::Knead:choice==3?IdleAction::Roll:choice==4?IdleAction::Ear:(_extras.catMode?IdleAction::Stretch:IdleAction::Turn);
      _idleStart = now;
      _targetX = _catX;
      _walking = false;
      return;
    }
    _targetX = random(CAT_MIN, CAT_MAX + 1);
    _nextWander = now + random(4500, 9500);
  }
  const float distance = _targetX - _catX;
  const float step = dt * (_chasing ? 0.115f : _foodPending ? 0.085f : (socialActive() ? 0.075f : 0.035f)) * (0.42f+0.58f*min(1.f,fabsf(distance)/14.f));
  _walking = fabsf(distance) > 0.5f;
  if (fabsf(distance) <= step) { _catX = _targetX; _walking = false; }
  else if (step > 0) _catX += distance > 0 ? step : -step;
  if (_foodPending && fabsf(_catX - _targetX) <= 1.0f) {
    _foodPending = false;
    _targetX = _catX;
    react(_pet.feed());  // nutrition changes only when the cat reaches the fish
    _nextWander = now + 4500;
  }
}

void Ui::handleTouch() {
  int32_t x = 0, y = 0;
  const bool down = _lcd.getTouch(&x, &y);
  const uint32_t now = millis();

  if(_view){
    if(down && !_touching){_view=false;_touching=true;_downHit=Hit::None;_holdDrawn=0;_swallow=true;_lastTouch=now;redrawAll();}
    return;
  }
  if (_mode == Mode::RoomMenu) {
    if (down) _lastTouch = now;
    if (down && !_touching) { _touching = true; _startX = x; _startY = y; _touchX = x; _touchY = y; }
    else if (down) { _touchX = x; _touchY = y; }
    else if (_touching) {
      _touching = false;
      if (abs(_touchX - _startX) < 12 && abs(_touchY - _startY) < 12) menuTap(_touchX, _touchY);
    }
    return;
  }
  if (_mode == Mode::MouseGame) {
    if (down) _lastTouch = now;
    if (down && !_touching) {
      _touching = true;
      if (y >= BTN_Y || y < HEADER_H) { exitMouseGame(); _downHit = Hit::None; }
      else if (!_gameDone && now - _gameStart < GAME_MS && now - _mouseStart < MOUSE_MS &&
               abs(x - gameTargetX(_gameFrame)) <= 20 && abs(y - STAGE_Y - gameTargetY(_gameFrame)) <= 16) {
        if (_score < 255) ++_score;
        spawnMouse(now);_gameFrame=now;drawMouseGame(now);
      }
    } else if (!down) _touching = false;
    return;
  }
  if (down && !_touching) {
    cancelIdle();
    _touching = true;
    _downAt = now;
    if(_mode==Mode::Play && _event) { stopSocial(now);_event=0;_nextWander=now+3500; }
    _startX = _touchX = x;
    _startY = _touchY = y;
    _swallow = _pet.sleeping() && _brightness <= BRIGHTNESS_NIGHT && now - _lastTouch > 10000;
    _lastTouch = now;
    _downHit = _swallow ? Hit::None : hitTest(x, y);
    if (_downHit == Hit::Cat || _downHit == Hit::Room) {
      if (!_foodPending) _targetX = _catX;
    } else if (_downHit != Hit::None && _downHit != Hit::Header && _downHit != Hit::Color && _downHit != Hit::Theme && _downHit != Hit::Mouse && _downHit != Hit::Menu && _downHit != Hit::Social && _downHit != Hit::Aquarium && _downHit != Hit::Plant && _downHit!=Hit::Window && _downHit!=Hit::Shelf && _downHit!=Hit::Tree) onPress(_downHit);
  } else if (down) {
    _lastTouch = now;
    _touchX = x; _touchY = y;
    if (_mode == Mode::Play && (_downHit == Hit::Cat || _downHit == Hit::Room)) {
      if (!_pet.sleeping() && !_foodPending && _anim != Reaction::Eat &&
          !(_downHit == Hit::Cat && hitTest(x,y)==Hit::Cat) &&
          (abs(x - _startX) > 12 || abs(y - _startY) > 12)) {
        if (!_chasing && _pet.stats().energy >= PLAY_ENERGY + 30) { _chasing = true; _anim = Reaction::None; }
      }
      if (!_chasing && _downHit == Hit::Cat && !_foodPending && _anim != Reaction::Eat && now - _downAt >= 250 && hitTest(x, y) == Hit::Cat) react(_pet.pet());
    }
    if (_downHit == Hit::Header && _mode == Mode::Play) {
      int w = min<uint32_t>(W, (now - _downAt) * W / RESET_HOLD_MS);
      if (w > _holdDrawn) {
        _lcd.fillRect(_holdDrawn, HEADER_H - 3, w - _holdDrawn, 3, pal::red);
        _holdDrawn = w;
      }
      if (now - _downAt >= RESET_HOLD_MS) {
        cancelRoomAction();
        _downHit = Hit::None;
        _mode = Mode::ConfirmReset;
        drawConfirm();
      }
    }
  } else if (_touching) {
    _touching = false;
    if (_mode == Mode::Play) {
      if (_chasing) {
        cancelRoomAction();
        Reaction r = _pet.play(); // one reward/cost per completed drag, never per frame
        react(r == Reaction::Play ? Reaction::Purr : r);
      } else if (_downHit==Hit::Social && now-_downAt<1000 && hitTest(_touchX,_touchY)==Hit::Social) openActions();
      else if ((_downHit==Hit::Aquarium||_downHit==Hit::Plant) && now-_downAt<1000 && hitTest(_touchX,_touchY)==_downHit) careDecoration(_downHit);
      else if ((_downHit==Hit::Window||_downHit==Hit::Shelf||_downHit==Hit::Tree) && now-_downAt<1000 && abs(_touchX-_startX)<12 && abs(_touchY-_startY)<12) startSocial(now,_downHit==Hit::Window?22:_downHit==Hit::Shelf?23:21);
      else if (_downHit == Hit::Color && hitTest(_touchX, _touchY) == Hit::Color) openCats();
      else if (_downHit == Hit::Theme && hitTest(_touchX, _touchY) == Hit::Theme) cycleTheme();
      else if (_downHit == Hit::Mouse && hitTest(_touchX, _touchY) == Hit::Mouse) {cancelRoomAction();_mode=Mode::RoomMenu;_menuPage=5;drawMenu();}
      else if (_downHit == Hit::Menu && hitTest(_touchX, _touchY) == Hit::Menu) openMenu();
      else if (_downHit == Hit::Cat && now - _downAt < 250 && !_foodPending && _anim != Reaction::Eat && hitTest(_touchX, _touchY) == Hit::Cat) react(_pet.pet());
      else if (_downHit == Hit::Room && now - _downAt < 500 && abs(_touchX - _startX) <= 12 && abs(_touchY - _startY) <= 12 && _touchY >= STAGE_Y + FLOOR_Y - 15 && _touchY < STAGE_Y + STAGE_H) placeFish(_touchX);
    }
    _downHit = Hit::None;
    if (_holdDrawn) {
      _holdDrawn = 0;
      if (_mode == Mode::Play) drawHeader(true);
    }
  }
}

void Ui::onPress(Hit hit) {
  switch (hit) {
    case Hit::Feed:
    case Hit::PlayBtn:
    case Hit::Sleep: {
      int i = int(hit);
      _pressedBtn = i;
      _pressedUntil = millis() + 150;
      drawButton(i, true);
      if (i == 0) placeFish(_catX < CAT_X ? W - 25 : 24);
      else {
        cancelRoomAction();
        react(i == 1 ? _pet.play() : _pet.toggleSleep());
      }
      break;
    }
    case Hit::Cat:
      react(_pet.pet());
      break;
    case Hit::Yes:
    case Hit::No:
      if (hit == Hit::Yes) {
        _pet.reset(); _catX = _targetX = CAT_X;
        // Keep purchases and coins, but reset plant's powered-on growth clock.
        _progress.stage = _progress.watered = 0; _progress.waterAge = 0; saveProgress();
        _extras.fishFed=0; _extras.fishAge=0; saveExtras();
      }
      cancelRoomAction();
      _mode = Mode::Play;
      _anim = Reaction::None;
      redrawAll();
      break;
    default:
      break;
  }
}

void Ui::react(Reaction r) {
  if (r == Reaction::None) return;
  cancelIdle();
  if (r == Reaction::FellAsleep) {
    _anim = Reaction::None;
    return;
  }
  if (r == Reaction::Snore) r = Reaction::Purr;    // sleeping cat: just some hearts
  if (r == _anim && r == Reaction::Purr && millis()-_animStart < 600) return;  // keep the running heart animation
  _anim = r;
  _animStart = millis();
  _animLen = animLength(r);
  _nextWander = _animStart + _animLen + 3000;
  if (!_foodPending && !_chasing) _targetX = _catX;
}

// --------------------------------------------------------------------------
// Backlight and LED
// --------------------------------------------------------------------------

void Ui::updateBacklight() {
  const uint8_t levels[]={110,200,255};
  uint8_t target=levels[_extras.brightness];
  if(_autoDim && _mode==Mode::Play && !_touching) {
    uint32_t idle=millis()-_lastTouch;
    if(_pet.sleeping() && idle>=10000UL) target=max(50,int(target)*45/100);
    else if(idle>=IDLE_DIM_MS) target=max(60,int(target)*70/100);
  }
  if(target!=_brightness){_brightness=target;_lcd.setBrightness(target);}
}

void Ui::updateLed() {
#if USE_RGB_LED
  const bool on = _pet.needsAttention() && (millis() % 3000) < 80;
  digitalWrite(PIN_LED_R, on ? LOW : HIGH);
#endif
}

void Ui::saveProgress() {
  Preferences prefs;
  if (prefs.begin("digicat_extra", false)) {
    prefs.putBytes("room", &_progress, sizeof(_progress)); prefs.end();
  }
}

void Ui::updateRoomProgress(uint32_t now) {
  bool changed = _progress.update(_pet.ageMinutes());
  if(_autoWeather && now-_weatherAt>=300000UL){_weatherAt=now;_extras.weather=(_extras.weather+1)%4;}

  if (_extras.updateFish(_pet.ageMinutes())) { saveExtras(); changed=true; }
  if (_focusRunning && now-_focusStart >= 1500000UL) { _focusRunning=false; _focusDone=true; if(_mode==Mode::RoomMenu) drawMenu(); }
  if (changed) saveProgress();
  if (now - _lastClock >= 1000) {
    _lastClock = now;
    tm local{};
    _clockValid = roomClockRead(local);
    if (_clockValid) {
      snprintf(_clockText, sizeof(_clockText), "%02d:%02d", local.tm_hour, local.tm_min);
      _clockNight = local.tm_hour >= 22 || local.tm_hour < 7;
    }
  }
  if (_event && (now-_eventStart>=social::duration(_event)||_pet.sleeping()||_mode!=Mode::Play)) {stopSocial(now);_event=0;}
  if (int32_t(now-_nextEvent)>=0) {
    _nextEvent=now+(_extras.catMode?1500UL:45000UL);
    if(_mode==Mode::Play&&!_pet.sleeping()&&!_touching&&!_foodPending&&!_chasing&&_anim==Reaction::None&&!_event) {
      if(_extras.catMode) startSocial(now);
      else { _event=random(1,5);_eventStart=now;_nextEvent=now+random(45000,100000);if(_event==4){cancelIdle();_targetX=CAT_MIN;_nextWander=now+6500;}if(_event==2){cancelIdle();_targetX=CAT_MAX;_nextWander=now+6500;} }
    }
  }
  if (_mode == Mode::RoomMenu && (changed || now - _menuRefresh >= ((_menuPage==2 && _focusRunning) ? 1000UL : 15000UL))) drawMenu();
}

void Ui::openMenu() {
  cancelRoomAction(); _anim = Reaction::None; _pressedBtn = -1;
  _mode = Mode::RoomMenu; _menuPage=0; _menuMessage = ""; _extraMessage=""; drawMenu();
}

void Ui::drawMenu() {
  _menuRefresh = millis();
  if(_menuPage==3) { drawCats(); return; }
  if(_menuPage==4) { drawLifeMenu(); return; }
  if(_menuPage==5) { drawGames(); return; }
  if(_menuPage==6) { drawActions(); return; }
  if(_menuPage) { drawExtrasMenu(); return; }
  _lcd.fillScreen(BG);
  _lcd.fillRect(0, 0, W, 34, HEADER_BG);
  _lcd.setTextDatum(textdatum_t::middle_center);
  _lcd.setFont(&fonts::FreeSansBold12pt7b); _lcd.setTextColor(pal::white);
  _lcd.drawString("My little home", 120, 17);
  _lcd.setFont(&fonts::Font2); _lcd.setTextColor(pal::ink);
  char text[48];
  snprintf(text, sizeof(text), "Coins: %u   %s", unsigned(_progress.coins), _clockValid ? _clockText : "Offline");
  _lcd.drawString(text, 120, 48);
  const char* names[] = {"Seed", "Sprout", "Leaves", "Flower"};
  const int ys[] = {66, 108, 150, 192};
  for (int y : ys) _lcd.fillRoundRect(10, y, 220, 36, 7, pal::white);
  _lcd.drawString(_progress.companion ? "Mode: Companion (tap)" : "Mode: Classic (tap)", 120, 84);
  if (_progress.stage == 3) snprintf(text, sizeof(text), "Flower: Harvest +5 coins");
  else if (_progress.watered) {
    uint32_t age = _pet.ageMinutes();
    uint32_t elapsed = age >= _progress.waterAge ? age - _progress.waterAge : 0;
    snprintf(text, sizeof(text), "%s: Growing %lum", names[_progress.stage], (unsigned long)(elapsed >= RoomProgress::GrowMinutes ? 0 : RoomProgress::GrowMinutes - elapsed));
  } else snprintf(text, sizeof(text), "%s: Tap to water", names[_progress.stage]);
  _lcd.drawString(text, 120, 126);
  _lcd.drawString(!(_progress.owned & RoomProgress::Lamp) ? "Lamp - Buy 8 coins" : (_progress.equipped & RoomProgress::Lamp) ? "Lamp - On (tap to hide)" : "Lamp - Off (tap to show)", 120, 168);
  _lcd.drawString(!(_progress.owned & RoomProgress::Cushion) ? "Cushion - Buy 12 coins" : (_progress.equipped & RoomProgress::Cushion) ? "Cushion(s) - On (tap to hide)" : "Cushion - Off (tap to show)", 120, 210);
  _lcd.drawString(_menuMessage, 120, 239);
  _lcd.setTextColor(pal::ink); _lcd.drawString("MORE >", 202, 255);
  _lcd.fillRoundRect(30, 268, 180, 46, 10, HEADER_BG);
  _lcd.setTextColor(pal::white); _lcd.drawString("BACK TO ROOM", 120, 291);
}

void Ui::menuTap(int x, int y) {
  if (_menuPage==3) { catsTap(x,y); return; }
  if (_menuPage==4) { lifeTap(x,y); return; }
  if (_menuPage==5) { gamesTap(x,y); return; }
  if (_menuPage==6) { actionsTap(x,y); return; }
  if (_menuPage) { extrasTap(x,y); return; }
  if (x>=165 && y>=246 && y<268) { _menuPage=1; drawMenu(); return; }
  if (x >= 30 && x < 210 && y >= 268 && y < 314) {
    _mode = Mode::Play; _lastMotion = millis(); _nextWander = _lastMotion + 3000; redrawAll(); return;
  }
  if (x < 10 || x >= 230) return;
  bool changed = false;
  if (y >= 66 && y < 102) {
    _progress.companion ^= 1; _pet.setCompanion(_progress.companion); changed = true;
    _menuMessage = _progress.companion ? "Relaxed care enabled" : "Original care enabled";
  } else if (y >= 108 && y < 144) {
    bool flower = _progress.stage == 3;
    if(flower) { _extras.plantCollection |= (1U<<_extras.plantKind); saveExtras(); }
    changed = _progress.waterOrHarvest(_pet.ageMinutes());
    _menuMessage = !changed ? "Already watered" : flower ? "Harvested! +5 coins" : "Watered! Give it time";
  } else if (y >= 150 && y < 186) {
    changed = _progress.buyOrToggle(RoomProgress::Lamp, 8); _menuMessage = changed ? "Lamp updated" : "Not enough coins";
  } else if (y >= 192 && y < 228) {
    changed = _progress.buyOrToggle(RoomProgress::Cushion, 12); _menuMessage = changed ? "Cushion updated" : "Not enough coins";
  } else return;
  if (changed) saveProgress();
  drawMenu();
}

void Ui::saveExtras() {
  Preferences prefs;
  if(prefs.begin("digicat_plus",false)) { prefs.putBytes("extra",&_extras,sizeof(_extras)); prefs.end(); }
}
void Ui::drawExtrasMenu() {
  _lcd.fillScreen(BG); _lcd.fillRect(0,0,W,34,HEADER_BG);
  _lcd.setTextDatum(textdatum_t::middle_center); _lcd.setFont(&fonts::FreeSansBold12pt7b); _lcd.setTextColor(pal::white);
  _lcd.drawString(_menuPage==1?"Room extras":"Desk tools",120,17);
  _lcd.setFont(&fonts::Font2); _lcd.setTextColor(pal::ink);
  char b[64];
  snprintf(b,sizeof(b),"Coins: %u",unsigned(_progress.coins)); _lcd.drawString(b,120,45);
  for(int i=0;i<5;++i) _lcd.fillRoundRect(8,60+i*39,224,33,6,pal::white);
  if(_menuPage==1) {
    const char* weathers[]={"Clear","Rain","Snow","Thunder"};
    snprintf(b,sizeof(b),"Weather: %s",weathers[_extras.weather]); _lcd.drawString(b,120,76);
    snprintf(b,sizeof(b),"Fish: %u / %s",unsigned(_extras.fishStage+1),_extras.fishStage==2?"Full grown":_extras.fishFed?"Growing":"Tap to feed"); _lcd.drawString(b,120,115);
    const char* plants[]={"Rose","Sunflower","Blue flower"};
    snprintf(b,sizeof(b),"Plant: %s",plants[_extras.plantKind]); _lcd.drawString(b,120,154);
    snprintf(b,sizeof(b),"Flowers collected: %u / 3",unsigned((_extras.plantCollection&1)+((_extras.plantCollection>>1)&1)+((_extras.plantCollection>>2)&1))); _lcd.drawString(b,120,193);
    snprintf(b,sizeof(b),"Cats: %s",_extras.catMode?"Two cats":"One cat"); _lcd.drawString(b,120,232);
  } else {
    const char* levels[]={"Low","Normal","High"}; snprintf(b,sizeof(b),"Brightness: %s",levels[_extras.brightness]); _lcd.drawString(b,120,76);
    if(_focusRunning) { unsigned left=(1500000UL-min<uint32_t>(millis()-_focusStart,1500000UL)+999)/1000; snprintf(b,sizeof(b),"Focus: %02u:%02u (stop)",left/60,left%60); }
    else snprintf(b,sizeof(b),_focusDone?"Break! Tap to restart":"Start 25 min focus");
    _lcd.drawString(b,120,115);
    _lcd.drawString(!(_extras.furniture&1)?"Bookshelf: Buy 15 coins":(_extras.furnitureOn&1)?"Bookshelf: On":"Bookshelf: Off",120,154);
    _lcd.drawString(!(_extras.furniture&2)?"Cat tree: Buy 20 coins":(_extras.furnitureOn&2)?"Cat tree: On":"Cat tree: Off",120,193);
    _lcd.drawString(_extras.catMode ? "Cat mode: Two cats" : "Cat mode: Single",120,232);
  }
  _lcd.setFont(&fonts::Font0); _lcd.drawString(_extraMessage,120,254);
  _lcd.fillRoundRect(8,270,70,42,7,HEADER_BG); _lcd.fillRoundRect(85,270,70,42,7,HEADER_BG); _lcd.fillRoundRect(162,270,70,42,7,HEADER_BG);
  _lcd.setFont(&fonts::Font2); _lcd.setTextColor(pal::white); _lcd.drawString("PREV",43,291); _lcd.drawString("ROOM",120,291); _lcd.drawString("NEXT",197,291);
}
void Ui::extrasTap(int x,int y) {
  if(y>=270 && y<312) {
    if(x>=8 && x<78) { --_menuPage; _extraMessage=""; drawMenu(); }
    else if(x>=85 && x<155) { _mode=Mode::Play; _lastMotion=millis(); _nextWander=_lastMotion+3000; redrawAll(); }
    else if(x>=162 && x<232) { _menuPage=_menuPage==1?2:4; _extraMessage=""; drawMenu(); }
    return;
  }
  if(x<8||x>=232||y<60||y>=255||((y-60)%39)>=33) return;
  int row=(y-60)/39; _extraMessage="";
  if(_menuPage==1) {
    if(row==0) { _extras.weather=(_extras.weather+1)%4;_autoWeather=0;saveLife(); }
    else if(row==1) { if(_extras.fishStage==2) _extraMessage="Tank is fully grown"; else _extraMessage=_extras.feedFish(_pet.ageMinutes())?"Fed! Grows in 15 min":"Already fed"; }
    else if(row==2) { if(_progress.stage==0&&!_progress.watered) _extras.plantKind=(_extras.plantKind+1)%3; else _extraMessage="Harvest first to change"; }
    else if(row==3) {
      static const char* collections[]={"None yet","Rose","Sunflower","Rose / Sunflower","Blue flower","Rose / Blue flower","Sunflower / Blue flower","All 3 collected!"};
      _extraMessage=collections[_extras.plantCollection];
    }
    else if(row==4) { openCats(); return; }
  } else {
    if(row==0) _extras.brightness=(_extras.brightness+1)%3;
    else if(row==1) { _focusRunning=!_focusRunning; _focusDone=false; _focusStart=millis(); }
    else if(row==2||row==3) {
      uint8_t bit=row==2?1:2; uint16_t cost=row==2?15:20;
      if(_extras.furniture&bit) _extras.furnitureOn^=bit;
      else if(_progress.coins>=cost) { _progress.coins-=cost; _extras.furniture|=bit; _extras.furnitureOn|=bit; saveProgress(); }
      else _extraMessage="Not enough coins";
    }
    else if(row==4) { openCats(); return; }
  }
  saveExtras(); drawMenu();
}


// Separate, directly visible coat picker. Single and duo selections are independent.
void Ui::openCats() {
  cancelRoomAction(); _anim=Reaction::None; _pressedBtn=-1;
  _mode=Mode::RoomMenu; _menuPage=3; drawMenu();
}
void Ui::drawCats() {
  _lcd.fillScreen(BG); _lcd.fillRect(0,0,W,34,HEADER_BG);
  _lcd.setTextDatum(textdatum_t::middle_center); _lcd.setFont(&fonts::FreeSansBold12pt7b); _lcd.setTextColor(pal::white); _lcd.drawString("Choose your cats",120,17);
  _lcd.setFont(&fonts::Font2);
  for(int i=0;i<2;++i) { bool chosen=int(_extras.catMode)==i; int x=8+i*116; _lcd.fillRoundRect(x,42,108,32,7,chosen?HEADER_BG:pal::white); _lcd.setTextColor(chosen?pal::white:pal::ink); _lcd.drawString(i?"TWO CATS":"ONE CAT",x+54,58); }
  int n=_extras.catMode?2:1;
  for(int i=0;i<n;++i) {
    int left=n==1?24:6+i*116, width=n==1?192:112, cx=left+width/2;
    uint8_t c=n==1?_coat:i?_extras.duoB:_extras.duoA;
    _lcd.fillRoundRect(left,82,width,159,8,pal::white);
    CatPose p; p.coat=c;p.fur=COAT_FUR[c];p.stripe=COAT_STRIPE[c];p.scale=n==1?0.83f:0.70f;
    drawCatSitting(_lcd,cx-4,174,p);
    _lcd.setFont(&fonts::Font0);_lcd.setTextColor(pal::ink);_lcd.drawString(COAT_NAME[c],cx,188);
    char number[16];snprintf(number,sizeof(number),"%u / %u",unsigned(c+1),unsigned(COAT_COUNT));_lcd.drawString(number,cx,200);
    _lcd.fillRoundRect(left+6,208,44,27,5,HEADER_BG);_lcd.fillRoundRect(left+width-50,208,44,27,5,HEADER_BG);
    _lcd.setFont(&fonts::Font2);_lcd.setTextColor(pal::white);_lcd.drawString("<",left+28,221);_lcd.drawString(">",left+width-28,221);
  }
  _lcd.setFont(&fonts::Font0);_lcd.setTextColor(pal::ink);_lcd.drawString(_extras.catMode?"Shared care - choose each coat":"Choose any of 12 coats",120,254);
  _lcd.fillRoundRect(30,268,180,46,10,HEADER_BG);_lcd.setTextColor(pal::white);_lcd.setFont(&fonts::Font2);_lcd.drawString("BACK TO ROOM",120,291);
}
void Ui::catsTap(int x,int y) {
  if(y>=268&&y<314&&x>=30&&x<210) { _mode=Mode::Play;_lastMotion=millis();_partnerAt=_lastMotion;_nextWander=_lastMotion+3000;_nextEvent=_lastMotion+(_extras.catMode?4500:45000);redrawAll();return; }
  if(y>=42&&y<74) {
    int newMode=x>=8&&x<116?0:x>=124&&x<232?1:-1;
    if(newMode>=0 && newMode!=_extras.catMode) { _extras.catMode=newMode; _catX=_targetX=newMode?156:120; _partnerX=_partnerTarget=76;saveExtras(); }
    drawMenu();return;
  }
  if(y<208||y>=235) return;
  int n=_extras.catMode?2:1;
  for(int i=0;i<n;++i) {
    int left=n==1?24:6+i*116,width=n==1?192:112;
    int delta=x>=left+6&&x<left+50?-1:x>=left+width-50&&x<left+width-6?1:0;
    if(!delta) continue;
    uint8_t& c=n==1?_coat:i?_extras.duoB:_extras.duoA;
    c=(c+COAT_COUNT+delta)%COAT_COUNT;
    if(n==1) { Preferences room; if(room.begin("digicat_room",false)) {room.putUChar("coat",_coat);room.end();} }
    else saveExtras();
    drawMenu();return;
  }
}
void Ui::movePartner(uint32_t now) {
  uint32_t dt=min<uint32_t>(now-_partnerAt,100);_partnerAt=now;
  if(_pet.sleeping() && (_progress.equipped&RoomProgress::Cushion)) { _partnerTarget=_sleepPadRight?83:154;float d=_partnerTarget-_partnerX,step=dt*.07f;_partnerX+=fabsf(d)<=step?d:(d>0?step:-step);_partnerWalking=false;return; }
  if(_pet.sleeping()) { if(fabsf(_partnerX-_catX)<62) _partnerX=_partnerTarget=constrain(_catX+(_catX>120?-68:68),float(CAT_MIN),float(CAT_MAX)); _partnerWalking=false; return; }
  bool social=socialActive();
  if(social) {
    const auto scene=::social::scene(_event,now-_eventStart);
    _partnerTarget=_socialMainRight?scene.b:scene.a;
  } else if(_touching && !_chasing) { _partnerTarget=_partnerX;_partnerWalking=false;return; }
  else if(_chasing||_foodPending) { _partnerTarget=constrain(_catX+(_catX>120?-58:58),float(CAT_MIN),float(CAT_MAX)); }
  else if(int32_t(now-_partnerWander)>=0) { _partnerTarget=_personality && random(0,3)==0?constrain(_catX+(_catX>120?-55:55),float(CAT_MIN),float(CAT_MAX)):float(random(CAT_MIN,CAT_MAX+1));_partnerWander=now+random(4500,8500); }
  if(!social && !_chasing && !_foodPending && fabsf(_partnerTarget-_catX)<47) _partnerTarget=constrain(_catX+(_catX>120?-58:58),float(CAT_MIN),float(CAT_MAX));
  float d=_partnerTarget-_partnerX,step=dt*(social||_chasing?0.075f:0.048f)*(0.42f+0.58f*min(1.f,fabsf(d)/14.f));
  _partnerWalking=fabsf(d)>0.5f;
  if(fabsf(d)<=step) {_partnerX=_partnerTarget;_partnerWalking=false;} else _partnerX+=d>0?step:-step;
}


bool Ui::socialActive() const {
  return _extras.catMode && social::isPair(_event) && _mode==Mode::Play && !_pet.sleeping() && !_touching && !_foodPending && !_chasing && _anim==Reaction::None;
}
void Ui::advanceSocial(uint32_t now) {
  if(!socialActive()||!social::needsArrival(_event)||_sceneArrived)return;
  const auto target=social::scene(_event,2200);
  const float a=_socialMainRight?target.a:target.b,b=_socialMainRight?target.b:target.a;
  if(now-_eventStart<2200)return;
  if(fabsf(_catX-a)<=1.5f&&fabsf(_partnerX-b)<=1.5f){_sceneArrived=true;_eventStart=now-2200;return;}
  // Freeze the choreography clock, not the cats. Move them to the marked positions first.
  _eventStart=now-2200;
  if(now-_sceneWall>=12000UL){stopSocial(now);} // no endlessly stalled event
}
void Ui::startSocial(uint32_t now,uint8_t requested) {
  if(!_extras.catMode||_mode!=Mode::Play) return;
  if(_pet.sleeping()||_foodPending||_chasing||_anim!=Reaction::None) {
    _roomMessage=_pet.sleeping()?"Cats are sleeping":"Cats are busy";_messageAt=now;return;
  }
  cancelIdle();
  _previewFurniture=0;_previewCushion=false;
  if(social::isPair(requested)) _event=requested;
  else {
    const bool tired=_pet.stats().energy<250;
    _event=social::choose(_seenSocial,_lastSocial,unsigned(random(0,1000)),tired,_extras.furnitureOn,(_progress.equipped&RoomProgress::Cushion)!=0);
    if(!_event){_seenSocial=0;_event=social::choose(0,_lastSocial,unsigned(random(0,1000)),tired,_extras.furnitureOn,(_progress.equipped&RoomProgress::Cushion)!=0);}
    if(!_event)return;
  }
  // Manual preview can show a temporary prop, with no purchase or save changes.
  if(requested){_previewFurniture=social::furnitureNeeded(_event)&~_extras.furnitureOn;_previewCushion=_event==20&&!(_progress.equipped&RoomProgress::Cushion);}
  _lastSocial=_event;_eventStart=_sceneWall=now;_sceneArrived=!social::needsArrival(_event);
  _socialMainRight=_catX>=_partnerX;_roomMessage="";
  _nextEvent=now+social::duration(_event)+8000;
  _nextWander=now+25000;_partnerWander=_nextWander;
}
void Ui::stopSocial(uint32_t now) {
  if(!social::isPair(_event)) return;
  if(now-_eventStart>=social::duration(_event))_seenSocial|=social::eventMask(_event);
  _event=0;_previewFurniture=0;_previewCushion=false;_targetX=_catX;_partnerTarget=_partnerX;
  _nextWander=now+2000;_partnerWander=now+2000;
  _nextEvent=now+random(5000,10000);
}
void Ui::openActions(){
  cancelRoomAction();_anim=Reaction::None;_mode=Mode::RoomMenu;_menuPage=6;_actionPage=0;drawMenu();
}
void Ui::drawActions(){
  _lcd.fillScreen(BG);_lcd.fillRect(0,0,W,34,HEADER_BG);_lcd.setTextDatum(textdatum_t::middle_center);_lcd.setFont(&fonts::FreeSansBold12pt7b);_lcd.setTextColor(pal::white);_lcd.drawString("Watch an action",120,17);
  const uint8_t order[]={26,27,28,29,21,22,23,7,17,20,5,6,8,9,10,11,12,13,14,15,16,18,19,24,25};
  _lcd.setFont(&fonts::Font2);
  for(int i=0;i<5;++i){uint8_t e=order[_actionPage*5+i];int y=42+i*41;_lcd.fillRoundRect(8,y,224,36,6,pal::white);_lcd.setTextColor(pal::ink);_lcd.drawString(social::label(e),120,y+14);if(social::furnitureNeeded(e)&&!(social::furnitureNeeded(e)&_extras.furnitureOn)){_lcd.setFont(&fonts::Font0);_lcd.drawString("Temporary furniture preview",120,y+28);_lcd.setFont(&fonts::Font2);}}
  _lcd.setFont(&fonts::Font0);_lcd.setTextColor(pal::ink);char page[20];snprintf(page,sizeof(page),"%u / 5  - tap an action",unsigned(_actionPage+1));_lcd.drawString(page,120,251);
  _lcd.fillRoundRect(8,270,70,42,7,HEADER_BG);_lcd.fillRoundRect(85,270,70,42,7,HEADER_BG);_lcd.fillRoundRect(162,270,70,42,7,HEADER_BG);_lcd.setFont(&fonts::Font2);_lcd.setTextColor(pal::white);_lcd.drawString("PREV",43,291);_lcd.drawString("AUTO",120,291);_lcd.drawString("NEXT",197,291);
}
void Ui::actionsTap(int x,int y){
  const uint8_t order[]={26,27,28,29,21,22,23,7,17,20,5,6,8,9,10,11,12,13,14,15,16,18,19,24,25};
  if(y>=270&&y<312){if(x>=8&&x<78){_actionPage=(_actionPage+4)%5;drawMenu();}else if(x>=162&&x<232){_actionPage=(_actionPage+1)%5;drawMenu();}else if(x>=85&&x<155){_mode=Mode::Play;_nextEvent=millis()+1000;redrawAll();}return;}
  if(x<8||x>=232||y<42||y>=247||(y-42)%41>=36)return;
  uint8_t e=order[_actionPage*5+(y-42)/41];
  _mode=Mode::Play;_lastMotion=_partnerAt=millis();
  if(_pet.sleeping()){_pet.toggleSleep();} // explicitly selecting an animation wakes the cats
  startSocial(millis(),e);redrawAll();
}
void Ui::careDecoration(Hit hit) {
  if(hit==Hit::Aquarium) {
    if(_extras.feedFish(_pet.ageMinutes())) {saveExtras();_roomMessage="Fish fed!";}
    else _roomMessage=_extras.fishStage==2?"Tank is fully grown":"Already fed";
  } else if(hit==Hit::Plant) {
    bool harvest=_progress.stage==3;
    if(_progress.waterOrHarvest(_pet.ageMinutes())) {
      if(harvest){_extras.plantCollection|=(1U<<_extras.plantKind);saveExtras();}
      saveProgress();_roomMessage=harvest?"Flower! +5 coins":"Watered!";
    } else _roomMessage="Already watered";
  }
  _messageAt=millis();
  if(_extras.catMode) _nextEvent=_messageAt+12000;
}

void Ui::moodBubble(int cx,int top,const char* msg){
  int w=82,x=constrain(cx-w/2,3,W-w-3),y=constrain(top-24,47,FLOOR_Y-40);
  _stage.fillRoundRect(x,y,w,18,6,pal::white);
  int tail=constrain(cx,x+8,x+w-8);
  _stage.fillTriangle(tail-4,y+16,tail+5,y+16,tail,y+23,pal::white);
  _stage.setFont(&fonts::Font0);_stage.setTextColor(pal::ink);_stage.setTextDatum(textdatum_t::middle_center);_stage.drawString(msg,x+w/2,y+9);
}
void Ui::loadLife(){
  Preferences p;if(!p.begin("digicat_life",true))return;
  _festival=p.getUChar("xmas",0)!=0;_moodBubbles=p.getUChar("bubbles",1)!=0;
  _autoWeather=p.getUChar("weather",0)!=0;_autoDim=p.getUChar("dim",0)!=0;
  _autoView=p.getUChar("view",0)!=0;_personality=p.getUChar("personality",1)!=0;
  _tomcat=p.getUChar("tomcat",0)!=0;
  _extraBest[0]=p.getUChar("bestwing",0);_extraBest[1]=p.getUChar("bestfish",0);p.end();_weatherAt=millis();
}
void Ui::saveLife(){
  Preferences p;if(!p.begin("digicat_life",false))return;
  p.putUChar("xmas",_festival);p.putUChar("bubbles",_moodBubbles);p.putUChar("weather",_autoWeather);
  p.putUChar("dim",_autoDim);p.putUChar("view",_autoView);p.putUChar("personality",_personality);
  p.putUChar("tomcat",_tomcat);
  p.putUChar("bestwing",_extraBest[0]);p.putUChar("bestfish",_extraBest[1]);p.end();
}
void Ui::drawLifeMenu(){
  _lcd.fillScreen(BG);_lcd.fillRect(0,0,W,34,HEADER_BG);_lcd.setTextDatum(textdatum_t::middle_center);_lcd.setTextColor(pal::white);_lcd.setFont(&fonts::FreeSansBold12pt7b);_lcd.drawString("Cat life & display",120,17);
  const char* labels[]={_festival?"Christmas: On":"Christmas: Off",_moodBubbles?"Mood bubbles: On":"Mood bubbles: Off",_personality?"Personality: Cool + sweet":"Personality: Matching",_autoWeather?"Weather: Auto cycle":"Weather: Manual",_autoDim?"Backlight: Auto step":"Backlight: Fixed",_autoView?"Idle view: On (2 min)":"Idle view: Off",_tomcat?"Tomcat details: On":"Tomcat details: Off","Watch cats now"};
  _lcd.setFont(&fonts::Font2);
  for(int i=0;i<8;++i){int y=39+i*28;_lcd.fillRoundRect(8,y,224,25,6,pal::white);_lcd.setTextColor(pal::ink);_lcd.drawString(labels[i],120,y+12);}
  _lcd.fillRoundRect(8,270,105,42,7,HEADER_BG);_lcd.fillRoundRect(127,270,105,42,7,HEADER_BG);_lcd.setTextColor(pal::white);_lcd.drawString("PREV",60,291);_lcd.drawString("ROOM",180,291);
}
void Ui::lifeTap(int x,int y){
  if(y>=270&&y<312){if(x>=8&&x<113){_menuPage=2;drawMenu();}else if(x>=127&&x<232){_mode=Mode::Play;_lastMotion=millis();redrawAll();}return;}
  if(x<8||x>=232||y<39||y>=263||(y-39)%28>=25)return;
  switch((y-39)/28){case 0:_festival^=1;break;case 1:_moodBubbles^=1;break;case 2:_personality^=1;break;case 3:_autoWeather^=1;_weatherAt=millis();break;case 4:_autoDim^=1;break;case 5:_autoView^=1;break;case 6:_tomcat^=1;break;case 7:enterView();return;}
  saveLife();drawMenu();
}
void Ui::enterView(){
  _mode=Mode::Play;_view=true;_pressedBtn=-1;_lastMotion=millis();_partnerAt=_lastMotion;
  _lcd.fillScreen(rgb(38,42,60));_lcd.setFont(&fonts::Font2);_lcd.setTextDatum(textdatum_t::middle_center);_lcd.setTextColor(rgb(190,192,210));_lcd.drawString("Tap anywhere to return",120,290);renderStage();
}
void Ui::drawGames(){
  _lcd.fillScreen(BG);_lcd.fillRect(0,0,W,34,HEADER_BG);_lcd.setTextDatum(textdatum_t::middle_center);_lcd.setTextColor(pal::white);_lcd.setFont(&fonts::FreeSansBold12pt7b);_lcd.drawString("Play with cats",120,17);
  const char* names[]={"Catch the mouse","Butterfly chase","Fish splash"};
  for(int i=0;i<3;++i){int y=54+i*65;_lcd.fillRoundRect(12,y,216,54,8,pal::white);_lcd.setFont(&fonts::Font2);_lcd.setTextColor(pal::ink);_lcd.drawString(names[i],120,y+16);char text[24];snprintf(text,sizeof(text),"Best: %u",unsigned(i?_extraBest[i-1]:_best));_lcd.setFont(&fonts::Font0);_lcd.drawString(text,120,y+36);}
  _lcd.fillRoundRect(30,268,180,46,10,HEADER_BG);_lcd.setTextColor(pal::white);_lcd.setFont(&fonts::Font2);_lcd.drawString("BACK TO ROOM",120,291);
}
void Ui::gamesTap(int x,int y){
  if(y>=268&&y<314&&x>=30&&x<210){_mode=Mode::Play;redrawAll();return;}
  if(x<12||x>=228||y<54||y>=238||(y-54)%65>=54)return;
  _gameKind=(y-54)/65; if(_pet.sleeping()||_pet.stats().energy<PLAY_ENERGY+30){_mode=Mode::Play;redrawAll();react(_pet.sleeping()?Reaction::Snore:Reaction::TooTired);return;}startMouseGame();
}
int Ui::gameTargetX(uint32_t now) const {float t=(now-_mouseStart)*.001f;return _gameKind?constrain(_mouseX+int(sinf(t*(_gameKind==1?5.f:3.f))*20),20,W-20):_mouseX;}
int Ui::gameTargetY(uint32_t now) const {float t=(now-_mouseStart)*.001f;return _gameKind?constrain(_mouseY+int(sinf(t*(_gameKind==1?7.f:4.f))*12),38,STAGE_H-18):_mouseY;}
