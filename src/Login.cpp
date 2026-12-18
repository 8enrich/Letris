#include "../include/Login.hpp"
#include "../include/raylibFunctions.hpp"
#include "AccelByteClient.hpp"
#include "../include/CloudProgress.hpp"
#include "../include/LogStrip.hpp"
#include <raylib.h>
#include <algorithm>

namespace {
constexpr float fieldX = 0.5f, fieldW = 0.42f, fieldH = 0.075f;
constexpr float emailY = 0.30f, passwordY = 0.46f, buttonY = 0.62f, guestY = 0.78f, offlineY = 0.89f, resumeY = 0.715f;
constexpr float buttonW = 0.20f, buttonH = 0.09f;

Rectangle Box(float cx, float y, float w, float h){
  const float W = settings::screenWidth, H = settings::screenHeight;
  return {W * (cx - w / 2), H * y, W * w, H * h};
}
bool Hover(Rectangle r){ return CheckCollisionPointRec(GetMousePosition(), r); }
}

Login::Login() : Screen() {}

void Login::OpenClose(){
  Screen::OpenClose();
  if(!shouldClose){ error.clear(); pending = false; }
}

void Login::Finish(Screens next){
  std::fill(password.begin(), password.end(), '\0');
  password.clear();
  nextScreen = next;
  OpenClose();
}

void Login::HandleTyping(std::string& field, bool masked){
  for(int c = GetCharPressed(); c > 0; c = GetCharPressed())
    if(c >= 32 && c < 127 && field.size() < 128) field.push_back((char)c);
  if((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !field.empty()) field.pop_back();
  if(IsKeyPressed(KEY_V) && (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL))){
    if(const char* clip = GetClipboardText())
      for(const char* p = clip; *p && field.size() < 128; ++p) if(*p >= 32 && *p < 127) field.push_back(*p);
  }
  (void)masked;
}

void Login::Submit(){
  if(pending || email.empty() || password.empty()) return;
  error.clear();
  pending = true;
  ab::BeginLogin(email, password);
}

void Login::SubmitResume(){
  if(pending) return;
  error.clear();
  pending = true;
  ab::BeginResumeLogin();
}

void Login::SubmitGuest(){
  if(pending) return;
  error.clear();
  pending = true;
  ab::BeginGuestLogin();
}

void Login::Tick(){
  const Rectangle emailBox = Box(fieldX, emailY, fieldW, fieldH), passwordBox = Box(fieldX, passwordY, fieldW, fieldH);
  const Rectangle loginBtn = Box(0.5f, buttonY, buttonW, buttonH), guestBtn = Box(0.5f, guestY, 0.30f, 0.06f), offlineBtn = Box(0.5f, offlineY, 0.30f, 0.06f), resumeBtn = Box(0.5f, resumeY, 0.34f, 0.05f);
  const bool sdkReady = ab::IsReady();
  const bool hasSaved = sdkReady && ab::HasSavedLogin();

  if(pending){
    std::string err;
    switch(ab::PollLogin(err)){
      case ab::LoginState::Succeeded: cloud_progress::OnLogin(); Finish(MENU); return;
      case ab::LoginState::Failed:    pending = false; error = err; break;
      default: break;
    }
  } else if(sdkReady){
    if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){
      if(Hover(emailBox)) passwordFocused = false;
      else if(Hover(passwordBox)) passwordFocused = true;
      else if(Hover(loginBtn)) Submit();
      else if(Hover(guestBtn)) SubmitGuest();
      else if(hasSaved && Hover(resumeBtn)) SubmitResume();
    }
    if(IsKeyPressed(KEY_TAB)) passwordFocused = !passwordFocused;
    if(IsKeyPressed(KEY_ENTER)){
      if(!passwordFocused && !email.empty()) passwordFocused = true;
      else Submit();
    }
    HandleTyping(passwordFocused ? password : email, passwordFocused);
  }
  if(!pending && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && Hover(offlineBtn)){ Finish(MENU); return; }

  BeginDrawing();
  Draw();
  EndDrawing();
}

void Login::Draw(){
  ClearBackground(Color{41, 16, 122});
  ray_functions::DrawFormatedText("Letris", {0.5, 0.08}, 0.12f, WHITE);
  ray_functions::DrawFormatedText("Log in with your AccelByte account", {0.5, 0.21}, 0.04f, RAYWHITE);

  auto field = [&](const char* label, float y, const std::string& value, bool masked, bool focused){
    const Rectangle r = Box(fieldX, y, fieldW, fieldH);
    DrawRectangleRec(r, Color{0, 0, 0, 140});
    DrawRectangleLinesEx(r, focused ? 3 : 1, focused ? Color{11, 229, 248, 255} : GRAY);
    ray_functions::DrawFormatedText(label, {fieldX - fieldW / 2 + 0.04, y - 0.045}, 0.035f, LIGHTGRAY);
    std::string shown = masked ? std::string(value.size(), '*') : value;
    if(focused && !pending && ((int)(GetTime() * 2) % 2 == 0)) shown += "|";
    const int fs = (int)(r.height * 0.5f);
    while(shown.size() > 1 && MeasureText(shown.c_str(), fs) > r.width - 20) shown.erase(0, 1);
    DrawText(shown.c_str(), (int)r.x + 10, (int)(r.y + r.height * 0.25f), fs, WHITE);
  };
  field("Email", emailY, email, false, !passwordFocused);
  field("Password", passwordY, password, true, passwordFocused);

  const bool sdkReady = ab::IsReady();
  const Rectangle loginBtn = Box(0.5f, buttonY, buttonW, buttonH);
  Color c = (!sdkReady || pending) ? Color{80, 80, 80, 200} : (Hover(loginBtn) ? Color{11, 229, 248, 255} : Color{11, 190, 220, 220});
  DrawRectangleRounded(loginBtn, 0.3f, 4, c);
  ray_functions::DrawFormatedText(pending ? "Logging in..." : "Login", {0.5, buttonY + 0.02}, 0.05f, WHITE);

  if(!sdkReady) ray_functions::DrawFormatedText("AccelByte SDK not configured (accelbyte_sdk_*.json)", {0.5, 0.55}, 0.03f, ORANGE);
  else if(!error.empty()) ray_functions::DrawFormatedText(error.c_str(), {0.5, 0.55}, 0.03f, Color{255, 90, 90, 255});

  ray_functions::DrawFormatedText("Login as guest", {0.5, guestY + 0.008}, 0.04f, (sdkReady && !pending && Hover(Box(0.5f, guestY, 0.30f, 0.06f))) ? WHITE : (sdkReady ? LIGHTGRAY : GRAY));
  ray_functions::DrawFormatedText("Play offline", {0.5, offlineY + 0.008}, 0.04f, Hover(Box(0.5f, offlineY, 0.30f, 0.06f)) ? WHITE : LIGHTGRAY);
  if(sdkReady && ab::HasSavedLogin())
    ray_functions::DrawFormatedText("Continue previous session", {0.5, resumeY + 0.005}, 0.035f, (!pending && Hover(Box(0.5f, resumeY, 0.34f, 0.05f))) ? WHITE : Color{11, 229, 248, 255});
  DrawSdkLogStrip();
}
