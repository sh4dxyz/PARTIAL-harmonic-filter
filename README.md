# PARTIAL — Harmonic Filter (V1)
Plugin VST3 (JUCE 8) : pitch tracking YIN, 7 harmoniques (H1–H7) + 7 inharmoniques (I1–I7, 1.5×…7.5× f0),
gain/ON/KILL par partiel, vue spectrale STATIC / MOVE / FINE ADJUST, détection via sidechain externe.

## Build macOS (Apple Silicon + Intel) et .pkg
    cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release -j
    ./packaging/build_pkg.sh      # -> dist/PARTIAL-1.0.0-macOS.pkg
Option : `-DPARTIAL_BUILD_AU=ON` pour l'Audio Unit. Sans CI : GitHub Actions (`.github/workflows/build-mac.yml`) produit le .pkg.
Le .pkg installe dans /Library/Audio/Plug-Ins/VST3. Non notarisé par défaut (clic droit > Ouvrir).
Windows : le CMake est déjà portable (à valider plus tard).
