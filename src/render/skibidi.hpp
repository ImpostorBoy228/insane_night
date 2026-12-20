#pragma once

class Skibidi {
public:
  Skibidi(int32_t zindex) : zindex(zindex) {}
  virtual ~Skibidi() {}
  virtual void collect(JohnPork &pork) = 0;
  virtual void onResize([[maybe_unused]] int pw, [[maybe_unused]] int ph) {}
  virtual void update(float dt) {}

  int32_t zindex;
  bool visible = true;

  std::function<void()> onClick;
  float hitX = 0, hitY = 0, hitW = 0, hitH = 0;

  void setHitbox(float x, float y, float w, float h) {
    hitX = x; hitY = y; hitW = w; hitH = h;
  }
  bool hitTest(float mx, float my) const {
    return mx >= hitX && mx < hitX + hitW && my >= hitY && my < hitY + hitH;
  }

  bool hasFrac = false;
  float frx = 0, fry = 0, frw = 0, frh = 0;
  void setFrac(float rx, float ry, float rw, float rh) {
    hasFrac = true;
    frx = rx; fry = ry; frw = rw; frh = rh;
  }
};
