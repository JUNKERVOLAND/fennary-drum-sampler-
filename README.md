# Fennary Drum Sampler

Sampler de 16 pads para trap (VST3 para Windows), hecho con [JUCE](https://juce.com).
Cada pad tiene pitch, decay, filtro pasa-bajos con resonancia, envio de reverb, pan, volumen y grupo de choke.
Efectos globales: reverb, compresor y master.

## Compilar
GitHub Actions compila en cada `push` (pestana **Actions** > ultimo run > artefacto `Fennary-Windows`).

En local (Windows, Visual Studio 2022 + CMake):

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Pruebas de audio sin interfaz (Linux/Mac/Windows): `-DFENNARY_BUILD_TESTS=ON` y ejecuta `FennaryTest <carpeta_con_wavs>`.

## Licencia
JUCE se usa bajo su licencia (revisa https://juce.com/legal/juce-8-licence/ si vas a vender el plugin).
