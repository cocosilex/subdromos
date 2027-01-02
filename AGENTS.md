# AGENTS.md

Instructions for coding agents working on `subdromos`, a C++20 OpenSubsonic desktop client (Dear ImGui, SDL3, OpenGL 3.3).

## Commands

```sh
./make.sh                                          # configure (RelWithDebInfo), build and run, from the repo root
cmake -B build -S . -DCMAKE_BUILD_TYPE=Debug       # configure
cmake --build build -j$(nproc)                     # build
ctest --test-dir build --output-on-failure         # run the unit tests, after building
cmake --build build --target docs                  # generate docs, fails on undocumented code (needs Doxygen)
cmake --build build --target format                # format src/ and tests/ with .clang-format (needs clang-format)
```

There is no linter. A change must at least build, pass the unit tests and the `docs` target, and be formatted with the `format` target.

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
- Run `assets/icons/subset.py` after adding an icon to `ui/style/icons.hpp`.
- Run `assets/icons/render.sh` after changing `assets/icons/subdromos-icon.svg`.

## Tests

- The tests are in `tests/`, use doctest and are built unless `SUBDROMOS_TESTS` is off. List new files in `tests/CMakeLists.txt`, with the sources they need.
- Add or update tests with any change to code they can reach: parsing, history, URLs and storage.
- Tests must not need a window, a sound device, a server or the user's files. Use `TemporaryDirectory` to access the disk.

## Threading

- Only the main thread may write `AppState`.
- Run blocking network work through `state.threadpool.enqueue`. Return results with `core::push_event`, which also wakes the main loop.
- Access `state.session` under `session_mut`.
- Keep `threadpool` the last member of `AppState`. Destroy `AppState` before `curl_global_cleanup`.
- For API calls, follow `fetch_list` in `net/requests.hpp`, including its `generation` check.
- Workers must not throw on unexpected JSON.

## Audio

- The miniaudio callback must not lock or decode.
- `audio::Player` public methods must stay safe to call from the UI thread.
- Never read the end of a track early, as this waits for the whole download.

## UI

- Take colors from `state.active_theme`, never `DarkTheme` directly. Call `theme::apply` after changing it.
- The window is only redrawn when needed. Animations must call `ui::redraw::request_frame` in every frame, or use `Spring` or `approach`, which do.
- Only the parts of the window that differ from the last frame are drawn, see `ui/rendering/frame_diff.hpp`. Never change the content of an existing texture, as it is not compared.
- Changes made by other threads must call `ui::redraw::wake`, never from the audio callback.
- Draw cover art with `components::draw_cover`, on every frame it is visible.
- Release textures while the OpenGL context still exists.

## Navigation

- The displayed page is `state.pages.current()`, see `core/page_history.hpp`. Never keep it elsewhere.
- Open a main page with `state.pages.open`, and an album, artist or playlist with `core::open_collection`. To only load its content again, use `core::load_collection`.
- Return with `core::go_back` and `core::go_forward`, which also reload content that was replaced. Do not call `PageHistory::back` or `forward` directly.
- Use `PageHistory::reset` only when logging in or out.
- To add a page, extend `core::View`, `Page::title` and the switch in `ui/window.cpp`. If it displays a collection, also extend `Page::has_collection` and `restore_page` in `core/library/pages.cpp`.

## Persistence and security

- Write settings and credentials with `write_private_file`, keeping them in separate files.
- Do not read `state.creds` after login; use `state.session`.
- Call `save_settings` after a change, at the end of a drag rather than on every frame.
