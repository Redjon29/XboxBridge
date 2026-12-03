# XboxBridge
Laboratoire expérimental Windows x64. Aucun firmware, clé, jeu ou SDK propriétaire inclus. Ce projet ne lance pas encore de jeu Xbox et ne modifie pas l'identité de la machine.

## V0.2
Extraire le ZIP et double-cliquer sur Tester.cmd. Le script exécute le diagnostic GPU V0.1 et analyse en lecture seule les imports du binaire XboxBridge lui-même. Il écrit rapport.txt à côté des exécutables.

BridgeInspect.exe accepte un fichier AMD64 PE32+ standard de 256 Mio maximum. Il ne charge ni n'exécute le fichier analysé. Les formats propriétaires, imports différés et fichiers liés ne sont pas pris en charge. Référence : https://learn.microsoft.com/en-us/windows/win32/debug/pe-format

## Validation V0.1
Test physique signalé par l'utilisateur : Ryzen 7 7800X3D, RX 6800 XT, D3D12 FL12_0, transfert GPU PASS (4096 octets). Ce test ne valide pas les interfaces Xbox.

## Compilation
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure

Le contrat ABI est propre à XboxBridge, non celui de Microsoft.
