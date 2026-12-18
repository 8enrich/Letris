# Findings while integrating the AccelByte C++ SDK into Letris

- **Windows TLS needs `CURL_CA_BUNDLE`.** Without a `cacert.pem` every call fails with "SSL peer certificate or SSH
  remote key was not OK (http 0)". It is documented in the SDK's `examples/README.md` but not in its main README.
- **`add_subdirectory` consumers must `find_package(nlohmann_json)`** themselves; the SDK's imported targets are not
  visible to the parent project. Letris also had to drop its own FetchContent copy of nlohmann_json to avoid two copies.
- **`AB_SERVICES` is case-sensitive** (`Iam`, `LoginQueue`, `CloudSave`) and a wrapper is silently skipped unless every
  service it needs is listed.
- **Conan's toolchain needs CMake policy CMP0091 = NEW**, so projects with `cmake_minimum_required(VERSION 3.5)` fail to
  configure until the minimum is raised to 3.21.
- **Score submission needs two modules.** The Leaderboard API is read-only; scores are written to a Social stat
  (`update` with a `MAX` strategy) and the leaderboard ranks that stat. The user's stat item must be created once
  (`create`), which fails harmlessly afterwards.
- **Namespace spelling:** the CloudSave and Leaderboard accessors live in `accelbyte::cloud_save` and
  `accelbyte::leaderboard`; the Social one in `accelbyte::social`.
- **Upstream Letris bug exposed by a Debug build:** `Shape::CheckCollisionCell` read the board cell before checking
  bounds ("vector subscript out of range" on the first frame of a solo game). Fixed in this fork.
- **Release builds of the SDK-linked game were quarantined by CrowdStrike Falcon** within ~15 s of linking, while
  the same code in Debug, or Release without the SDK, was not.
