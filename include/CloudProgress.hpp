#pragma once

// Keeps the local top-5 (settings::highscores / highlevels) in sync with the AccelByte cloud save.
namespace cloud_progress {
void OnLogin();  // start loading the saved progress (call once after a successful login)
void Pump();     // call every frame: merges the cloud copy in as soon as it arrives
void Save();     // upload the current top-5 (call after the local top-5 changed)
}
