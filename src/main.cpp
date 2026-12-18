#include "../include/Window.hpp"
#include "../include/Settings.hpp"
#include "../include/Menu.hpp"
#include "../include/Options.hpp"
#include "../include/Game.hpp"
#include "../include/Pause.hpp"
#include "../include/GameOver.hpp"
#include "../include/Coop.hpp"
#include "../include/ScreenManager.hpp"
#include "../include/CoopOptions.hpp"
#include "../include/Stats.hpp"
#include "../include/SoloOptions.hpp"
#include "AccelByteClient.hpp"
#include "../include/Login.hpp"
#include "../include/CloudProgress.hpp"
#include <raylib.h>
#include <memory>
#include <iostream>
#include <exception>

#ifndef _DEBUG
#pragma comment(linker, "/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup")
#endif

int main() {
    std::string abError;
    if (!ab::Init(abError)) std::cerr << "AccelByte SDK init failed: " << abError << std::endl;
    InitAudioDevice();
    Window window{settings::screenWidth, settings::screenHeight, settings::fps, "Letris"};
    try{
      Board board{settings::boardPosition, settings::boardWidthHeight,
                                          settings::cellSize, settings::padding};
      settings::SetSettings();
      ScreenManager screenManager;
      screenManager.AddScreen(GAME, nullptr);
      screenManager.AddScreen(COOP, nullptr);
      screenManager.AddScreen(SOLOOPTIONS, std::make_unique<SoloOptions>());
      screenManager.AddScreen(COOPOPTIONS, std::make_unique<CoopOptions>());
      screenManager.AddScreen(OPTIONS, std::make_unique<Options>());
      screenManager.AddScreen(EXIT, nullptr);
      screenManager.AddScreen(MENU, std::make_unique<Menu>());
      screenManager.AddScreen(PAUSE, std::make_unique<Pause>());
      screenManager.AddScreen(GAMEOVER, std::make_unique<GameOver>());
      screenManager.AddScreen(STATS, std::make_unique<Stats>());
      screenManager.AddScreen(LOGIN, std::make_unique<Login>());
      while(!IsWindowReady() && !IsAudioDeviceReady()){}
      if (!settings::db["WINDOWED"]) settings::FullScreen();
      while (!screenManager.ShouldClose()) {
          screenManager.ResetGameScreenIfNeeded(&board);
          cloud_progress::Pump();
          screenManager.UpdateScreen();
      }
    }
    catch(std::exception& e){
      settings::db["LOG"].push_back(e.what());
    }
    std::ofstream o(std::string(ASSETS_PATH)+ "user_settings.json");
    o << std::setw(4) << settings::db << std::endl;

    ab::Shutdown();
    CloseAudioDevice();
    return 0;
}

