RUTHLESS — Windows installer build kit

This folder contains:
- ruthless.cpp: application source
- build.bat: local Windows build + installer script
- installer.iss: Inno Setup installer definition
- build.yml: GitHub Actions workflow definition

IMPORTANT:
This is a build kit, not prebuilt binaries. The application uses Windows and
Direct3D 11 and must be compiled on Windows with MSVC and the Windows SDK.
The build targets x64 and C++17.

Local build:
1. Install Visual Studio 2022 Build Tools with "Desktop development with C++".
2. Install Inno Setup 6.
3. Open "x64 Native Tools Command Prompt for VS 2022".
4. Change directory to this folder.
5. Run: build.bat
6. Ruthless.exe and RuthlessSetup.exe will be created in this folder.

GitHub Actions:
Place the workflow definition at .github/workflows/build.yml, then push a
change or manually run it from the Actions tab. The "RuthlessSetup" artifact
contains both Ruthless.exe and RuthlessSetup.exe.

The workflow verifies compilation and installer creation. Running the
frame-generation feature still requires a compatible Windows 10 2004+ system
and Direct3D 11-capable GPU.
