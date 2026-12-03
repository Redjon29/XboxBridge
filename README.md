# XboxBridge

Laboratoire expérimental de compatibilité native x64 sous Windows. Aucun firmware, clé, jeu ou SDK propriétaire inclus. Les tests utilisent uniquement des programmes synthétiques construits depuis les sources.

## V0.1
- Diagnostic CPU, RAM, GPU, Direct3D 12 et budget VRAM.
- Test réel de transfert GPU et vérification des données en retour.
- Contrat ABI indépendant, testé avec un programme invité synthétique.
- Compilation et tests automatisés Windows x64.

Ce projet ne lance pas encore de jeu Xbox et ne modifie pas l'identité de la machine. Le contrat ABI est propre à XboxBridge, non celui de Microsoft.

## Compilation
```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```
Lancer `build\Release\XboxBridge.exe` pour le diagnostic et `build\Release\XboxBridge.exe --self-test` pour tester le transfert D3D12 (nécessite un adaptateur compatible). Les résultats restent locaux.

## Recherche
XCL, OpenScarlett, OpenEra, XValkyrie : pistes indépendantes de compatibilité native. Les interfaces Direct3D 12 de la console diffèrent de celles du PC. La traduction des shaders et du modèle mémoire reste à étudier.
