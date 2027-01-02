<div align="center">

<img src="./assets/icons/subdromos-icon.svg" alt="" width="80" height="80">
<br>
<i>(logo by @ilwan07)</i>

<h1>subdromos</h1>

[![CI](https://github.com/cocosilex/subdromos/actions/workflows/ci.yml/badge.svg)](https://github.com/cocosilex/subdromos/actions/workflows/ci.yml)

### A fast, keyboard-driven Navidrome / OpenSubsonic client

</div>

<div align="center">
    <table>
      <tr>
        <td colspan="2">
          <img width="1650" height="964" alt="Albums page" src="https://subdromos.cocosilex.org/images/screenshots/main.avif" />
        </td>
      </tr>
      <tr>
        <td width="50%">
          <img width="1650" height="964" alt="Custom playlist with lyrics open" src="https://subdromos.cocosilex.org/images/screenshots/lyrics.avif" />
        </td>
        <td width="50%">
          <img width="1650" height="964" alt="Appearance tab in settings" src="https://subdromos.cocosilex.org/images/screenshots/themes.avif" />
        </td>
      </tr>
    </table>
</div>

## Project status
subdromos is in early development. 
Expect bugs and missing features.

subdromos should work on most linux distributions.
macOS/Windows are untested and will break.

## Building from source
Dependencies listed below are required to build the project with CMake 3.25.1 or later and a C++20 compiler installed.

```sh
git clone https://github.com/cocosilex/subdromos.git
cd subdromos
./make.sh # configure CMake, build and run
```

To run the tests, use `ctest --test-dir build --output-on-failure` after building. Add `-DSUBDROMOS_TESTS=OFF` to the CMake configuration to skip them.

## Dependencies
subdromos depends on a few libraries, which made this project possible.

- GUI: SDL3, Dear ImGui, OpenGL
- Sound: miniaudio
- Fonts: Plus Jakarta Sans, Lucide Icons
- OpenSSL, curl, nlohmann/json, Fontconfig, stb_image

In order to build it locally you need SDL3, OpenGL, OpenSSL, curl and fontconfig installed on your system.

## License
This project is licensed under [GPL-3.0](LICENSE).
