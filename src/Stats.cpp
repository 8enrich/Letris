#include "../include/LogStrip.hpp"
#include "../include/Stats.hpp"
#include "raylib.h"
#include "AccelByteClient.hpp"
#include <string>
#include <vector>

Stats::Stats():
  returnButton(ScreenButton("<", Vec2<double>{1.0f/30, 1.0f/50}, 1.0f/20, MENU)),
  buttonManager(new ButtonManager(buttons)), bgImage(settings::bgImage)
{}

Stats::~Stats(){
  for(Button *button : buttons) delete button;
  delete buttonManager;
  delete bgImage;
}

void Stats::Tick(){
  OptionsHandling();
  BeginDrawing();
  Draw();
  buttonManager->Tick();
  EndDrawing();
}

void Stats::Draw(){
  ClearBackground(BLACK);
  ray_functions::DrawImage(bgImage);
  ray_functions::DrawFormatedText("HIGHSCORES", Vec2<double>{1.0f/2, 1.0f/5}, 1.0f/13, RAYWHITE);
  ray_functions::DrawFormatedText("Scores:", Vec2<double>{1.0f/4, 1.0f/3.5}, 1.0f/20, RAYWHITE);
  const bool online = ab::IsLoggedIn();
  ray_functions::DrawFormatedText(online ? "Global top 5:" : "Levels:", Vec2<double>{3.0f/4, 1.0f/3.5}, 1.0f/20, RAYWHITE);
  for(int i = 0; i < 5; i++){
    ray_functions::DrawFormatedText(TextFormat("%d", settings::highscores[i]), Vec2<double>{1.0f/4, (1 + 0.17 *(i + 1))/3.2},
        1.0f/20, RAYWHITE);
    if(!online) ray_functions::DrawFormatedText(TextFormat("%d", settings::highlevels[i]), Vec2<double>{3.0f/4, (1 + 0.17 *(i + 1))/3.2},
        1.0f/20, RAYWHITE);
  }
  if(online) DrawGlobal();
  DrawSdkLogStrip();
}

// Right-hand column: the AccelByte leaderboard (Social stat -> Leaderboard ranking).
void Stats::DrawGlobal(){
  std::vector<ab::LeaderboardEntry> entries;
  std::string error;
  const Vec2<double> row0{3.0f/4, (1 + 0.17)/3.2};
  switch(ab::PollLeaderboard(entries, error)){
    case ab::LeaderboardState::Loading:
    case ab::LeaderboardState::Idle:
      ray_functions::DrawFormatedText("loading...", row0, 1.0f/30, LIGHTGRAY);
      break;
    case ab::LeaderboardState::Failed:
      ray_functions::DrawFormatedText(error.c_str(), row0, 1.0f/40, Color{255, 90, 90, 255});
      break;
    case ab::LeaderboardState::Ready:
      if(entries.empty()) ray_functions::DrawFormatedText("no scores yet", row0, 1.0f/30, LIGHTGRAY);
      for(size_t i = 0; i < entries.size() && i < 5; i++){
        const auto& e = entries[i];
        std::string who = e.isMe ? "you" : e.userId.substr(0, 6);
        ray_functions::DrawFormatedText(TextFormat("%d. %s  %d", e.rank, who.c_str(), (int)e.points),
            Vec2<double>{3.0f/4, (1 + 0.17 *(i + 1))/3.2}, 1.0f/22, e.isMe ? Color{11, 229, 248, 255} : RAYWHITE);
      }
      break;
  }
}

void Stats::OptionsHandling(){
  Screens screen = buttonManager->GetScreen();
  if(screen != NOTSCREEN){
    buttonManager->ResetScreen();
    nextScreen = screen;
    OpenClose();
  }
  if(GetKeyPressed() == KEY_ESCAPE) OpenClose();
}

void Stats::OpenClose(){
  Screen::OpenClose();
  if(!shouldClose){
  	returnButton.SetScreen(nextScreen);
    ab::RefreshLeaderboard();
  }
}
