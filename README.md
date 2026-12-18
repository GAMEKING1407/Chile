# Chile

## Setup

The compiled CEF binaries (`Release/` and `Resources/`) aren't tracked in git because of file sizes. To get them:

1.  download the matching build from [CEF Automated Builds](https://spotifycdn.com)
2.  Drop the `Release/` and `Resources/` folders into:
    ```text
    cef_binary_158.0.3+g8c29be2+chromium-158.0.8127.18_windows64/
    ```

## Build (Windows x64)

You'll need Visual Studio 2022 (C++ build tools), CMake, and Ninja. Open a **VS 2022 Developer PowerShell** in the repo root and run:

```powershell
cmake -S cef_binary_158.0.3+g8c29be2+chromium-158.0.8127.18_windows64 -B cef_binary_158.0.3+g8c29be2+chromium-158.0.8127.18_windows64/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build cef_binary_158.0.3+g8c29be2+chromium-158.0.8127.18_windows64/build --target Chile
```

The output builds to `cef_binary_158.0.3+g8c29be2+chromium-158.0.8127.18_windows64/build/tests/cefsimple/Release/`.

## License

MPL-2.0 — see [LICENSE](LICENSE).

## Story

Was made by me- because I wanted a better browsing experience-

### FEATURES:

<hr>

- **15+ built in themes!**

- **Built in search!**

- **Adblocker**

<hr>

### DEDICATIONS:

- #### **MY MOM** <br> For always being there for me. 

<br>
