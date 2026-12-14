# Building Hornet

## You need

- Windows 10 or 11, 64-bit.
- Visual Studio 2022 Build Tools with the C++ workload (MSVC x64, CMake and Ninja come with it) and the Windows 10/11
  SDK.
- Python 3 (the `py` launcher): the build runs `tools/port/draft.py` to generate the stubs of the game code.

## Build

```powershell
scripts\build.cmd msvc-release build
```

`scripts\build.cmd` sets up the Visual Studio environment, configures and builds. The first configure downloads SDL3
and libchdr, pinned by commit and checked by SHA-256 (`cmake/Sdl3.cmake`, `cmake/Libchdr.cmake`), into `local\deps\`.
The shaders are compiled with the DXC of the Windows SDK. The program is
`local\build\msvc-release\src\app\hornet.exe`; `msvc-debug` is the debug preset.

## Test

```powershell
scripts\build.cmd msvc-release quick
```

The quick tests need nothing else. The data tests read your own disc image from `local\` (any `.chd` there, or
`SPE_DISC`) and are skipped without one.

## Run

```powershell
local\build\msvc-release\src\app\hornet.exe play --disc "D:\path\to\Daytona USA (USA).chd"
```

`hornet.exe` with no arguments plays (the disc found as the README says); `hornet.exe help` lists its other commands
(headless runs, frame captures and the disc tools).

## A portable build

```powershell
scripts\package.cmd
```

It makes `local\dist\Hornet\` (the exe, `hornet.ini`, the launcher, the licences) and a zip beside it.
