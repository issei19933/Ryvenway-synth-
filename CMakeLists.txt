name: Build Windows VST3

on:
  push:
    branches: [ main, master ]
  workflow_dispatch:

jobs:
  build:
    runs-on: windows-latest
    steps:
      - uses: actions/checkout@v4

      - name: Configurer (CMake + JUCE)
        run: cmake -S . -B build -G "Visual Studio 17 2022" -A x64

      - name: Compiler (Release)
        run: cmake --build build --config Release --parallel

      - name: Rassembler les fichiers
        shell: pwsh
        run: |
          New-Item -ItemType Directory -Force -Path dist | Out-Null
          Copy-Item -Recurse "build/RyvenwaySynth_artefacts/Release/VST3/Ryvenway Synth.vst3" dist/
          Copy-Item "build/RyvenwaySynth_artefacts/Release/Standalone/Ryvenway Synth.exe" dist/
          Copy-Item README.md dist/

      - name: Publier l'artefact
        uses: actions/upload-artifact@v4
        with:
          name: RyvenwaySynth-Windows
          path: dist
