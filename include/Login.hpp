#pragma once
#include "Screen.hpp"
#include "Settings.hpp"
#include <string>

// First screen: log in to AccelByte (IAM) or play offline.
class Login : public Screen {
public:
  Login();
  void Tick() override;
  void OpenClose() override;
private:
  void Draw() override;
  void HandleTyping(std::string& field, bool masked);
  void Submit();
  void SubmitGuest();
  void SubmitResume();
  void Finish(Screens next);
  std::string email, password, error;
  bool passwordFocused = false;
  bool pending = false;
};
