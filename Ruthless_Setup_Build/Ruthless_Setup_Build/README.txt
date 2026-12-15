RUTHLESS — Windows installer build kit

This folder contains:
- ruthless.cpp: application source
- build.bat: local Windows build + installer script
- installer.iss: Inno Setup installer definition
- build.yml: GitHub Actions workflow

IMPORTANT:
This archive is a build kit, not the finished RuthlessSetup.exe.
The supplied application is Windows/D3D11 code, so it must be compiled on
Windows with Visual Studio C++ Build Tools and Inno Setup 6.

Local build:
1. Install Visual Studio 2022 Build Tools with "Desktop development with C++".
2. Install Inno Setup 6.
3. Open "x64 Native Tools Command Prompt for VS 2022".
4. Change directory to this folder.
5. Run: build.bat
6. The installer will be created as RuthlessSetup.exe.

GitHub Actions:
Put these files in a GitHub repository, keeping build.yml at
.github/workflows/build.yml. Push or manually run the workflow.
Download the "RuthlessSetup" artifact from the completed workflow.

Note: the build process may still expose source-level or graphics-driver
issues that can only be verified by compiling and running on Windows.
