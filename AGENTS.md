# AGENTS.md

Instructions for coding agents working on `subdromos`, a C++20 OpenSubsonic desktop client (Dear ImGui, SDL3, OpenGL 3.3).

## Commands

```sh
./make.sh                                          # configure (Debug), build and run, from the repo root
cmake -B build -S . -DCMAKE_BUILD_TYPE=Debug       # configure
cmake --build build -j$(nproc)                     # build
cmake --build build --target docs                  # generate docs, fails on undocumented code (needs Doxygen)
cmake --build build --target format                # format src/ with .clang-format (needs clang-format)
```

There are no tests or linter. A change must at least build, pass the `docs` target and be formatted with the `format` target.

## Code documentation

All code must be documented with Doxygen comments.

- Use `/** ... */` blocks, and `///<` for trailing member comments.
- Give each file an `@file` block with an `@brief`.
- Document every class, struct, enum, function and member, in the header where it is declared. Document file-local entities where they are defined.
- Use `@brief`, `@param`, `@tparam`, `@return` and `@throws` as applicable.
- Document threading, ownership and lifetime requirements where they exist.
- Update the documentation in the same change as the code it describes.

## Build rules

- List every new `.cpp` in `CMakeLists.txt`.
- Keep FetchContent dependencies pinned. To update one, change both its commit and hash.
- Run `assets/icons/subset.py` after adding an icon to `ui/icons.hpp`.
- Run `assets/icons/render.sh` after changing `assets/icons/subdromos-icon.svg`.

## Threading

- Only the main thread may write `AppState`.
- Run blocking network work through `state.threadpool.enqueue`. Return results by pushing a callback onto `state.appstate_events` under `event_mutex`.
- Access `state.session` under `session_mut`.
- Keep `threadpool` the last member of `AppState`. Destroy `AppState` before `curl_global_cleanup`.
- For API calls, follow `fetch_list` in `core/library.cpp`, including its `generation` check.
- Workers must not throw on unexpected JSON.

## Audio

- The miniaudio callback must not lock or decode.
- `audio::Player` public methods must stay safe to call from the UI thread.
- Never read the end of a track early, as this waits for the whole download.

## UI

- Take colors from `state.active_theme`, never `DarkTheme` directly. Call `theme::apply` after changing it.
- Draw cover art with `components::draw_cover`, on every frame it is visible.
- Release textures while the OpenGL context still exists.

## Persistence and security

- Write settings and credentials with `write_private_file`, keeping them in separate files.
- Do not read `state.creds` after login; use `state.session`.
- Call `save_settings` after a change, at the end of a drag rather than on every frame.
