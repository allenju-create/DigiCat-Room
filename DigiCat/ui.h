// DigiCat - screen layout, animations and touch handling
#pragma once
#include "display.h"
#include "pet.h"
#include "room_progress.h"
#include "room_extras.h"

class Ui {
 public:
  Ui(LGFX& lcd, Pet& pet) : _lcd(lcd), _pet(pet), _stage(&lcd) {}
  void begin();
  void update();  // call every loop

 private:
  enum class Mode : uint8_t { Play, ConfirmReset, MouseGame, RoomMenu };
  enum class IdleAction : uint8_t { None, Groom, Stretch, Turn, Knead, Roll, Ear };
  enum class Hit : int8_t { None = -1, Feed, PlayBtn, Sleep, Cat, Room, Color, Theme, Mouse, Menu, Header, Yes, No, Social, Aquarium, Plant, Window, Shelf, Tree };

  void redrawAll();
  void drawHeader(bool force);
  void drawStats(bool force);
  void drawButtons();
  void drawButton(int i, bool pressed);
  void drawConfirm();
  void renderStage();
  void drawRoom(bool night);
  void drawRoomControls(bool night);
  void drawBubble(int x, int y, Reaction what);
  void moodBubble(int cx,int top,const char* msg);
  void drawLifeMenu(); void lifeTap(int x,int y);
  void drawGames(); void gamesTap(int x,int y);
  void saveLife(); void loadLife();
  void enterView();
  uint8_t _festival=0, _moodBubbles=1, _autoWeather=0, _autoDim=0, _autoView=0, _personality=1;
  uint8_t _gameKind=0, _extraBest[2]={0,0};
  bool _view=false, _sleepPads=false, _sleepPadRight=true;
  uint8_t _tomcat=0;
  float _gazeA=0,_gazeB=0,_liftA=0,_liftB=0;
  float _turnA=0,_turnB=0,_phaseA=0,_phaseB=0;
  int8_t _dirA=1,_dirB=-1;
  int _drawY1=168,_drawY2=161;
  uint32_t _poseAt=0;
  uint32_t _weatherAt=0;
  int gameTargetX(uint32_t now) const;
  int gameTargetY(uint32_t now) const;

  void handleTouch();
  Hit  hitTest(int x, int y) const;
  void onPress(Hit hit);
  void react(Reaction r);
  void updateBacklight();
  void updateLed();
  void placeFish(int x);
  void openCats();
  void drawCats();
  void catsTap(int x,int y);
  void movePartner(uint32_t now);
  void startSocial(uint32_t now,uint8_t requested=0);
  void stopSocial(uint32_t now);
  void openActions(); void drawActions(); void actionsTap(int x,int y);
  uint8_t visibleFurniture() const { return _extras.furnitureOn | _previewFurniture; }
  bool visibleCushions() const { return (_progress.equipped&RoomProgress::Cushion)||_previewCushion; }
  uint8_t _actionPage=0, _previewFurniture=0;
  bool _previewCushion=false, _sceneArrived=false;
  uint32_t _seenSocial=0, _sceneWall=0;
  void advanceSocial(uint32_t now);
  void careDecoration(Hit hit);
  bool socialActive() const;
  bool _socialMainRight=true;
  uint8_t _lastSocial=0;
  const char* _roomMessage="";
  uint32_t _messageAt=0;
  uint8_t activeCoat() const { return _extras.catMode ? _extras.duoA : _coat; }
  float _partnerX=76, _partnerTarget=76;
  uint32_t _partnerAt=0, _partnerWander=0;
  bool _partnerWalking=false;
  void cycleTheme();
  void startMouseGame();
  void updateMouseGame(uint32_t now);
  void drawMouseGame(uint32_t now);
  void spawnMouse(uint32_t now);
  void exitMouseGame();
  void cancelIdle();
  void saveProgress();
  void saveExtras();
  void drawExtrasMenu();
  void extrasTap(int x,int y);
  RoomExtras _extras{};
  uint8_t _menuPage=0;
  uint32_t _focusStart=0;
  bool _focusRunning=false, _focusDone=false;
  const char* _extraMessage="";
  void openMenu();
  void drawMenu();
  void menuTap(int x, int y);
  void updateRoomProgress(uint32_t now);
  RoomProgress _progress{};
  uint32_t _menuRefresh = 0, _lastClock = 0;
  bool _clockValid = false, _clockNight = false;
  char _clockText[6] = "--:--";
  uint8_t _event = 0;
  uint32_t _eventStart = 0, _nextEvent = 0;
  const char* _menuMessage = "";
  void moveCat(uint32_t now);
  void cancelRoomAction();

  LGFX&       _lcd;
  Pet&        _pet;
  LGFX_Sprite _stage;

  Mode     _mode = Mode::Play;
  uint32_t _seenRevision = 0;
  int8_t   _shownPct[4] = {-1, -1, -1, -1};
  char     _shownHeader[24] = "";
  bool     _shownSleeping = false;

  // touch
  bool     _touching = false;
  bool     _swallow = false;
  Hit      _downHit = Hit::None;
  uint32_t _downAt = 0;
  uint32_t _lastTouch = 0;
  int8_t   _pressedBtn = -1;
  uint32_t _pressedUntil = 0;
  int      _holdDrawn = 0;

  // Room interactions (coat is stored separately from the original pet save).
  float _catX = 120.0f, _targetX = 120.0f;
  uint32_t _lastMotion = 0, _nextWander = 0;
  int _touchX = 0, _touchY = 0, _startX = 0, _startY = 0;
  bool _chasing = false, _foodPending = false, _walking = false;
  int _foodX = 120;
  uint8_t _coat = 0, _theme = 0;
  IdleAction _idleAction = IdleAction::None;
  uint32_t _idleStart = 0;
  uint32_t _gameStart = 0, _mouseStart = 0, _gameFrame = 0;
  int _mouseX = 120, _mouseY = 80;
  uint8_t _score = 0, _best = 0;
  bool _gameDone = false, _gameReward = false;

  // animation
  Reaction _anim = Reaction::None;
  uint32_t _animStart = 0;
  uint32_t _animLen = 0;
  uint32_t _lastFrame = 0;
  uint32_t _nextBlink = 0;
  uint32_t _blinkUntil = 0;
  uint32_t _nextLook = 0;
  int8_t   _look = 0;

  uint8_t  _brightness = BRIGHTNESS_ACTIVE;

};
