<div align="center">

<img src="./assets/icons/subdromos-icon.svg" alt="" width="80" height="80">
<i>(logo made by @ilwan07)</i>

<h1>subdromos</h1>

### Lightweight OpenSubsonic / Navidrome client

</div>

## Project status
subdromos is in early development. 
Expect bugs and missing features.

It should work on most Linux distributions.
Windows/macOS remain untested and will probably break.

## Building from source
Dependencies listed below are required to build the project with CMake 3.25.1 or later and a C++20 compiler installed.

```sh
git clone https://github.com/cocosilex/subdromos.git
cd subdromos
./make.sh # configure CMake, build and run
```

## Dependencies
subdromos depends on a few libraries, which made this project possible.

- GUI: SDL3, Dear ImGui, OpenGL
- Sound: miniaudio
- Fonts: Plus Jakarta Sans, Lucide Icons
- OpenSSL, Curl, nlohmann/json, Fontconfig, stb_image

Note that CMake downloads on its own Dear ImGui, nlohmann/json, miniaudio and stb_image. The fonts are already in the repo too.

## License
This project is licensed under [GPL-3.0](LICENSE).
