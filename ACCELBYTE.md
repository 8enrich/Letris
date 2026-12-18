# Letris + AccelByte C++ SDK

This fork adds online features to [Letris](https://github.com/8enrich/Letris), an open-source raylib Tetris clone,
using the public [AccelByte C++ SDK](https://github.com/AccelByte/accelbyte-cpp-sdk) (v2.0.0). The game itself is
unchanged apart from a small bug fix; every SDK call lives in one file, `src/AccelByteClient.cpp`.

| Feature | SDK modules | Where |
|---|---|---|
| Email login | IAM wrapper (`login_with_password`) | `Login` screen |
| Guest login | IAM wrapper (`login_with_device_id`) | `Login` screen |
| Personal-best score submission | Social (stat update, `MAX` strategy) | game over |
| Global top 5 | Leaderboard (`list_all_time`) | Stats screen |
| Top 5 that follows your account | CloudSave (player record `letris-progress`) | after login and game over |

## How the integration is laid out

- `src/AccelByteClient.hpp/.cpp`: a small facade (`ab::BeginLogin`, `ab::SubmitScore`, ...). It is the only file that
  includes SDK headers, so `windows.h` (pulled in by the SDK's HTTP stack) never meets `raylib.h`.
- **Nothing blocks the render loop.** The SDK returns futures; each call runs on a worker thread and the game polls it
  once per frame without waiting (`PollLogin`, `PollLeaderboard`, `PollProgress`). Uploads are fire and forget.
- `src/Login.cpp`: the first screen. Email + password, "Login as guest", or "Play offline".
- `src/CloudProgress.cpp`: merges the cloud top 5 with the local one (union, best five win), so nothing is lost when
  you play offline or on another device.

The git history is meant to be read in order: build with the SDK, login screen, leaderboard, guest login + cloud save.

## Setup

### 1. A namespace with a stat and a leaderboard

In your AGS namespace, create:

1. A **stat** with code `letris-highscore`, set by `CLIENT`, minimum 0, public.
2. A **leaderboard** with code `letris-highscore`, all-time, descending, ranked by that stat.

Different codes? Set `AB_LETRIS_STAT_CODE` and `AB_LETRIS_LEADERBOARD_CODE`. CloudSave needs no setup.

### 2. Config files

Copy `accelbyte_sdk_config.example.json` and `accelbyte_sdk_oauth.example.json` to `accelbyte_sdk_config.json` and
`accelbyte_sdk_oauth.json` and fill them in. The SDK looks in the working directory, then `~/.accelbyte`
(`AB_*` environment variables override the files, see the SDK's `docs/configuration.md`). The real files hold
secrets and are git-ignored. `base_url` must be `https`.

### 3. Build

Requirements: C++17 compiler, CMake 3.21+, Conan 2, Ninja. On Windows, run `build.bat` (loads the Visual Studio
environment, installs the SDK's dependencies with Conan, builds with Ninja). It expects the SDK next to this folder in
`..\sdk\cpp` (`git clone --branch v2.0.0 https://github.com/AccelByte/accelbyte-cpp-sdk.git ..\sdk\cpp`) or set
`AB_SDK_DIR`. raylib is fetched by CMake.

```powershell
.\build.bat          # Release, into build\
```

### 4. Run

```powershell
.\run.bat            # runs build-debug\ if present, else build\
```

On Windows the SDK has no OS certificate store, so `CURL_CA_BUNDLE` must point to a `cacert.pem`; `run.bat` finds the
one Conan downloads. Without it login fails with "SSL peer certificate or SSH remote key was not OK". To run from
the folder that holds your config files, set `AB_CONFIG_DIR` first.

## Known caveats

- Letris's art and music have no attribution in the upstream repository; check their licenses before redistributing.
- Some corporate endpoint-protection tools quarantine unsigned Release builds that combine networking and a window.
  Code-sign the executable or ask your security team for an exclusion.
- See [FINDINGS.md](FINDINGS.md) for SDK friction found along the way.
