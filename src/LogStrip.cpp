#include "../include/LogStrip.hpp"
#include "../include/Settings.hpp"
#include "AccelByteClient.hpp"
#include <raylib.h>
#include <string>

void DrawSdkLogStrip(){
  constexpr size_t lines = 5;
  constexpr int fontSize = 14, lineHeight = 17;
  const auto log = ab::RecentLog(lines);
  if(log.empty()) return;
  const int top = settings::screenHeight - (int)lines * lineHeight - 4;
  DrawRectangle(0, top - 2, settings::screenWidth, (int)lines * lineHeight + 6, Color{0, 0, 0, 170});
  int y = top + (int)(lines - log.size()) * lineHeight;
  for(const auto& entry : log){
    std::string text = entry;
    while(text.size() > 1 && MeasureText(text.c_str(), fontSize) > settings::screenWidth - 12) text.pop_back();
    DrawText(text.c_str(), 6, y, fontSize, Color{170, 255, 190, 255});
    y += lineHeight;
  }
}
