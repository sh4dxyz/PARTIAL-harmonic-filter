# PARTIAL — Harmonic Filter (V1)
Plugin VST3 (JUCE 8) : pitch tracking YIN, 7 harmoniques (H1–H7) + 7 inharmoniques (I1–I7, 1.5×…7.5× f0),
gain/ON/KILL par partiel, vue spectrale STATIC / MOVE / FINE ADJUST, détection via sidechain externe.

## Build macOS (Apple Silicon + Intel) et .pkg
    cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release -j
    ./packaging/build_pkg.sh      # -> dist/PARTIAL-1.0.0-macOS.pkg
Option : `-DPARTIAL_BUILD_AU=ON` pour l'Audio Unit. Sans CI : GitHub Actions (`.github/workflows/build-mac.yml`) produit le .pkg.
Le .pkg installe dans /Library/Audio/Plug-Ins/VST3. Non notarisé par défaut (clic droit > Ouvrir).
Windows : le CMake est déjà portable (à valider plus tard).

## Cahier des charges V1.5 — état d'implémentation
Fait : pitch tracking (YIN), H1–H7, I1–I7 détectés comme pics hors série harmonique (dédoublonnés, repli 1.5×…7.5×),
résiduel spectral, MONO/FREE (POLY = MONO pour l'instant), STATIC/MOVE/FINE ADJUST, Spectral Freeze, Capture (comparaison),
Frequency Zoom, Time/Gain Resolution, Isolation (SOLO), routage libre partiel → SPACE / SPREAD / MOVEMENT,
Dry / FX Return, détection par sidechain externe, visualisation FX (anneau violet).
À faire : POLY réel, traitement dynamique, sortie sidechain (non supportée par VST3), suite du cahier des charges
(le texte reçu s'arrête au code couleur de la section 5).

Build CI : l'artefact `PARTIAL-macOS` (.pkg) apparaît dans l'onglet Actions après un run vert.
