# XboxBridge
Laboratoire expérimental Windows x64. Aucun firmware, clé, jeu ou SDK propriétaire inclus. Ce projet ne lance pas encore de jeu Xbox et ne modifie pas l'identité de la machine.

## V0.3
Extraire le ZIP puis double-cliquer sur Tester.cmd. Le rapport est enregistré dans rapport.txt.
- Diagnostic GPU et transfert de 4096 octets.
- Analyse statique des imports PE32+ du module BridgeGuest.dll.
- BridgeHost charge le module synthétique BridgeGuest.dll compilé séparément avec le chargeur standard Windows.
- ABI v1 : horloge, journal, lecture/écriture d'une zone de 256 octets; validation des limites et rejet des versions incompatibles.
- Tests positifs et négatifs automatisés. Runtime C++ statique.
Le contrat est propre à XboxBridge, pas celui de Microsoft. La DLL est du code natif Windows de confiance, exécuté dans le même processus; ce n'est pas un bac à sable et ne doit pas être remplacée par un binaire inconnu. Les services sont des callbacks, pas une interception d'appels système Xbox.

## Validation précédente
V0.1 : test physique Ryzen 7 7800X3D, RX 6800 XT, FL12_0, GPU PASS.
V0.2 : analyse du propre exécutable de test, 84 imports, GPU PASS. Aucun exécutable Xbox testé.
BridgeInspect accepte un PE AMD64 standard de 256 Mio maximum, sans l'exécuter; pas de prise en charge des formats propriétaires ou imports différés.

## Compilation
```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```
