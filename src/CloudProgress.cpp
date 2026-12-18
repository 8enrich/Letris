#include "../include/CloudProgress.hpp"
#include "../include/Settings.hpp"
#include "AccelByteClient.hpp"
#include <algorithm>
#include <set>
#include <utility>
#include <vector>

namespace cloud_progress {
namespace {
ab::Progress Current()
{
    return {settings::highscores, settings::highlevels};
}
}  // namespace

void OnLogin() { ab::LoadProgress(); }

void Pump()
{
    ab::Progress cloud;
    bool found = false;
    if (!ab::PollProgress(cloud, found)) return;

    // Union of local and cloud entries (same score+level counts once), best five win. Nothing is ever lost:
    // playing offline, or on another device, then logging in merges both histories.
    std::set<std::pair<int, int>, std::greater<>> merged;
    for (size_t i = 0; i < settings::highscores.size(); ++i)
        if (settings::highscores[i] > 0) merged.insert({settings::highscores[i], settings::highlevels[i]});
    if (found)
        for (size_t i = 0; i < cloud.scores.size() && i < cloud.levels.size(); ++i)
            if (cloud.scores[i] > 0) merged.insert({cloud.scores[i], cloud.levels[i]});

    auto it = merged.begin();
    for (int i = 0; i < 5; ++i) {
        const int score = it != merged.end() ? it->first : 0;
        const int level = it != merged.end() ? it->second : 0;
        if (it != merged.end()) ++it;
        settings::highscores[i] = score;
        settings::highlevels[i] = level;
        settings::db["HIGHSCORES"][i] = score;
        settings::db["HIGHLEVELS"][i] = level;
    }
    Save();  // make the cloud copy match the merged result
}

void Save() { ab::SaveProgress(Current()); }

}  // namespace cloud_progress
