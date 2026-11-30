# Ryvenway Synth

Synthétiseur hybride VST3 (Windows) — 3 oscillateurs multi-synthèse, bruit, sub, 2 filtres, 3 enveloppes, 2 LFO, matrice de modulation 8 slots, 4 macros, 4 effets.

## Moteurs de synthèse (par oscillateur)

| Mode | Macro A | Macro B | Macro C | Macro D |
|---|---|---|---|---|
| Soustractive (VA, polyBLEP) | Forme (scie → carré → triangle) | Largeur d'impulsion | Dérive analogique | Saturation |
| Wavetable (10 tables) | Position | Warp (bend) | Sync | Réduction (bitcrush) |
| Additive (1–256 harmoniques) | Harmoniques | Brillance | Pair / impair | Phase |
| FM (phase, feedback) | Position porteuse | Index | Ratio | Feedback |
| AM | Position | Profondeur | Ratio | Forme modulante |
| Ring | Position | Mix | Ratio libre (inharmonique) | Forme modulante |
| Granulaire (32 grains/voix) | Position | Taille | Densité | Dispersion |
| Spectrale | Morph | Décalage spectral | Peigne | Flou |
| Sample | Début | Boucle | Inversé | Lo-Fi |

Plus : bruit blanc/rose/brun (stéréo), sub-oscillateur, unisson jusqu'à 8 voix par oscillateur (désaccord + largeur stéréo), 16 voix de polyphonie, mono/legato/portamento, pédale de sustain, molette, aftertouch, pitch bend.

- **Tables d'ondes** : Sinus, Analogique, Verre, Voix (formants), Harmonique, Numérique, PWM, Fil Orange (wavefolding), Cristal, Sombre. Toutes à bande limitée (mipmaps par octave → pas d'aliasing dans les aigus).
- **Filtres** : passe-bas 12/24, Ladder, passe-haut 12/24, passe-bande, coupe-bande, peak, peigne — drive, suivi clavier, enveloppe 2. Série ou parallèle.
- **Effets** : distorsion (douce, dure, fold, bitcrush), chorus, delay (sync tempo, ping-pong), reverb.
- **Sample** : charge WAV / AIFF / FLAC / OGG / MP3 (le granulaire utilise le même sample). Par défaut : un piano feutré entièrement synthétisé (aucun enregistrement externe).
- **17 presets usine**, sauvegarde de tes propres presets dans `Documents/Ryvenway/Ryvenway Synth Presets`.

## Obtenir le VST3 sans rien installer (GitHub)

1. Crée un dépôt GitHub (par ex. `Ryvenway-Synth`) et envoie-y **tout le contenu de ce dossier** (y compris le dossier caché `.github`).
2. Onglet **Actions** → le workflow « Build Windows VST3 » se lance tout seul (≈ 10 min). Sinon : « Run workflow ».
3. Une fois terminé (coche verte), ouvre l'exécution → en bas, **Artifacts** → télécharge `RyvenwaySynth-Windows`.
4. Copie le dossier `Ryvenway Synth.vst3` dans `C:\Program Files\Common Files\VST3\`, puis relance un scan des plugins dans Cubase (Studio → Gestionnaire de plug-ins VST).
   `Ryvenway Synth.exe` est la version autonome (sans DAW).

## Compiler sur ton PC (optionnel)

Prérequis : Visual Studio 2022 (charge « Développement desktop en C++ »), CMake ≥ 3.22, Git.

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Le VST3 se trouve ensuite dans `build/RyvenwaySynth_artefacts/Release/VST3/`.

## Structure du code

- `Source/dsp/` — moteur audio en C++ pur (indépendant de JUCE) : tables d'ondes, oscillateurs, filtres, enveloppes, LFO, effets, voix.
- `Source/Parameters.*` — les ~170 paramètres automatisables.
- `Source/Presets.*` — presets usine et utilisateur.
- `Source/PluginEditor.*`, `Source/LookAndFeel.h` — interface (noir + fil orange).
- `tests/` — tests : rendu de chaque mode, charge CPU, chargement des presets, sauvegarde d'état, captures d'écran.

## Licence

Le code du synthé est à toi. Il s'appuie sur le framework **JUCE 8**, qui a sa propre licence : vérifie les conditions sur juce.com avant de vendre ou distribuer le plugin.
